#include <string.h>

#include "core/core.h"
#include "core/engine/engine.h"
#include "core/frame/window.h"
#include "core/draw/draw.h"
#include "core/host/host.h"
#include "core/src/internal.h"
#include "platform/web/host/host.h"
#include "records/refusal.h"

enum {
    viewport_width = 0,
    viewport_height = 1,
    viewport_inverse_width = 2,
    viewport_inverse_height = 3,
    viewport_floats = 4,
    word_bits = 32,
    red_shift = 24,
    green_shift = 16,
    blue_shift = 8,
    byte_mask = 255,
    place_shift = 16,
    image_fit_shift = 17,
    image_box_shift = 20,
    image_box_most = 4095,
    wake_rounding_us = 999,
    wake_us_per_ms = 1000,
    wake_ms_cap = 0x7fffffff
};

_Static_assert((uint32_t)jui_row_arena_capacity < 1u << image_fit_shift, "an address of a component packs beside its fit");
_Static_assert((uint32_t)jui_data_arena_capacity < 1u << image_fit_shift, "an address of the data packs beside its fit");
_Static_assert((uint64_t)jui_core_instance_cap * jui_draw_batch_limit < 1u << place_shift, "a draw part's place packs into one word");

typedef struct {
    uint32_t count;
    uint32_t refused;
    uint32_t pointers;
    uint32_t ticks;
    uint32_t due;
} Batch;

static _Alignas(8) uint8_t inbox[jui_core_inbox_bytes];
static JuiEngine engine;
static uint32_t accepted;
static JuiA11yMirror mirror;
static struct render_instance instances[jui_core_instance_cap];
static JuiDrawing drawing;
static float viewport[viewport_floats];
static uint32_t outbox_taken;
static bool changed = true;
static uint32_t batch_next;
static uint32_t fill_rounds;
static bool batch_drawn;
static bool look_again;
static bool shown_known;
static uint64_t shown_digest;
static uint32_t cursor_told;

static bool inside(const JuiWindow *window, uint32_t start, uint32_t size) {
    return jui_frame_range_inside((JuiRange){window->start, window->end}, start, size);
}

bool core_tell(uint32_t moment, JuiBytes bytes) {
    return core_listener.hear(&engine, moment, bytes);
}

static bool tell(uint32_t moment) {
    return core_tell(moment, (JuiBytes){0, 0});
}

void core_redraw(void) {
    changed = true;
}

void jui_web_redraw(void) {
    core_redraw();
}

bool core_open_atlas(void) {
    fill_rounds = 0;
    bool reset = core_atlas_reset();
    jui_draw_open(&drawing, core_atlas());
    changed = true;
    return reset;
}

void jui_web_device_lost(uint32_t time_ms) {
    core_blank_lost(time_ms);
}

void jui_web_device_returned(void) {
    core_blank_returned();
    core_atlas_forget();
    jui_draw_images_lost(&drawing);
    fill_rounds = 0;
    core_redraw();
}

void jui_web_start(void) {
    jui_engine_init(&engine);
    jui_a11y_reset(&mirror);
    (void)tell(core_started);
    accepted = 0;
    look_again = false;
    shown_known = false;
    cursor_told = jui_cursor_default;
    (void)core_open_atlas();
    core_fonts_clear();
    core_edit_reset();
    core_blank_reset();
}

uint32_t jui_web_theme(uint32_t theme, uint32_t density) {
    bool chosen = jui_host_theme(theme, jui_host_mode(), density);
    changed = changed || chosen;
    return chosen ? 1u : 0u;
}

uint8_t *jui_core_inbox(void) {
    return inbox;
}

uint32_t jui_web_inbox(void) {
    return core_address(inbox);
}

uint32_t jui_web_inbox_capacity(void) {
    return sizeof inbox;
}

const JuiA11yMirror *jui_core_a11y(void) {
    return &mirror;
}

static bool request_catalogs(void) {
    JuiBytes name = {0, 0};
    bool asked = false;
    for (uint32_t slot = jui_engine_wanted_catalog(&engine, &name); slot != RECORDS_NONE; slot = jui_engine_wanted_catalog(&engine, &name)) {
        const char *text = 0;
        memcpy(&text, &name.bytes, sizeof text);
        (void)host_catalog(text, name.length);
        asked = true;
    }
    return asked;
}

static uint32_t apply_one(JuiBytes record) {
    if (core_listener.apply(&engine, record) == jui_apply_ok) {
        return 0;
    }
    (void)records_refusal(&engine.writer, record.bytes, record.length, records_code_validation_failed);
    return 1;
}

static bool frame_due(JuiBytes record, uint32_t kind) {
    RecordsFrame frame;
    if (kind != records_kind_frame || record.length < sizeof frame) {
        return false;
    }
    memcpy(&frame, record.bytes, sizeof frame);
    uint64_t wake = jui_engine_wake_at(&engine);
    return wake != UINT64_MAX && wake <= frame.time;
}

static void accept_one(Batch *batch, JuiBytes record, uint32_t kind) {
    batch->count++;
    if (core_blank_refuses(&engine, record, kind)) {
        return;
    }
    batch->due |= frame_due(record, kind) ? 1 : 0;
    batch->pointers += kind == records_kind_pointer ? 1 : 0;
    batch->ticks += kind == records_kind_frame ? 1 : 0;
    batch->refused |= apply_one(record);
}

static bool only_pointers_or_ticks(const Batch *batch) {
    return batch->refused == 0 && batch->count == batch->pointers + batch->ticks;
}

static uint32_t whole_record(uint32_t offset, uint32_t limit, uint32_t *kind) {
    RecordsHeader header;
    if (offset + records_header_bytes > limit) {
        return 0;
    }
    memcpy(&header, inbox + offset, sizeof header);
    *kind = header.kind;
    return header.length >= records_header_bytes && header.length <= limit - offset ? header.length : 0;
}

static bool accept_until_sent(Batch *batch, uint32_t limit) {
    uint32_t kind = 0;
    uint32_t sent = engine.action_count;
    uint32_t length = whole_record(accepted, limit, &kind);
    while (length != 0 && engine.action_count == sent) {
        accept_one(batch, (JuiBytes){inbox + accepted, length}, kind);
        accepted += length;
        length = whole_record(accepted, limit, &kind);
    }
    accepted = length != 0 ? accepted : 0;
    return length != 0;
}

uint32_t jui_web_accept(uint32_t length) {
    Batch batch = {0, 0, 0, 0, 0};
    bool more = accept_until_sent(&batch, length < sizeof inbox ? length : sizeof inbox);
    bool asked = request_catalogs();
    look_again = look_again || batch.pointers > 0 || batch.due != 0;
    changed = changed || asked || (batch.count > 0 && !only_pointers_or_ticks(&batch));
    return batch.count | batch.refused << jui_core_refused_bit | (more ? 1u << jui_core_more_bit : 0u);
}

static uint32_t clear_colour(void) {
    uint32_t colour = sdk_token(sdk_token_color_background);
    uint32_t red = colour >> red_shift & byte_mask;
    uint32_t green = colour >> green_shift & byte_mask;
    uint32_t blue = colour >> blue_shift & byte_mask;
    return red | green << blue_shift | blue << green_shift | (colour & byte_mask) << red_shift;
}

static bool send_viewport(const struct render_surface *surface) {
    viewport[viewport_width] = (float)surface->width;
    viewport[viewport_height] = (float)surface->height;
    viewport[viewport_inverse_width] = surface->width > 0 ? 1.0f / (float)surface->width : 0.0f;
    viewport[viewport_inverse_height] = surface->height > 0 ? 1.0f / (float)surface->height : 0.0f;
    return host_viewport(viewport);
}

static bool request_images(void) {
    JuiImageRequest request;
    bool sent = true;
    while (jui_draw_image_request(&drawing, &engine, &request)) {
        const char *url = 0;
        memcpy(&url, &request.url.bytes, sizeof url);
        uint32_t width = request.box_width < image_box_most ? request.box_width : image_box_most;
        uint32_t placed = request.url.length | request.fit << image_fit_shift | width << image_box_shift;
        sent = host_picture(url, placed, request.picture, request.size) && sent;
    }
    return sent;
}

uint32_t jui_web_image_ready(uint32_t picture, uint32_t loaded) {
    bool known = jui_draw_image_ready(&drawing, picture, loaded);
    changed = changed || known;
    return known ? 1 : 0;
}

static bool send_part(void) {
    uint32_t limit = jui_draw_batches(&drawing) * jui_core_instance_cap;
    uint32_t total = drawing.total < limit ? drawing.total : limit;
    return core_signs_send() && host_draw_part(instances, drawing.list.count, clear_colour(), drawing.list.first | total << place_shift);
}

static bool paint(void) {
    bool drawn = jui_draw_frame(&drawing, &engine, instances, jui_core_instance_cap);
    jui_engine_signs_unknown(&engine, drawing.unknown.owner, drawing.unknown.signs, drawing.unknown.count);
    if (drawing.images.left != jui_row_none) {
        jui_engine_pictures_left(&engine, drawing.images.left, drawing.images.shown);
    }
    return drawn && request_images();
}

static bool tell_cursor(void) {
    uint32_t cursor = jui_engine_cursor(&engine) | (jui_engine_gliding(&engine) ? (uint32_t)jui_core_cursor_gliding : 0u);
    cursor |= (jui_ways_all & ~jui_engine_ways(&engine)) << jui_core_cursor_closed_shift;
    if (cursor != cursor_told && !host_cursor(cursor)) {
        return false;
    }
    cursor_told = cursor;
    return true;
}

static uint32_t settle(bool waiting) {
    uint32_t update = jui_a11y_update(&mirror, &engine);
    bool told = update == 0 || host_a11y(mirror.bytes, update);
    bool pointed = tell_cursor();
    changed = waiting;
    look_again = mirror.pending || !told || !pointed || jui_engine_due(&engine);
    return changed || look_again ? jui_core_frame_again : 0;
}

static uint32_t finish(void) {
    batch_next = 0;
    shown_known = batch_drawn && core_publish_edit(&engine);
    shown_digest = jui_draw_digest(&engine);
    if (shown_known) {
        core_blank_drawn();
    }
    uint32_t again = settle(core_glyphs_step(drawing.missing));
    return (shown_known ? jui_core_frame_drawn : 0) | again;
}

static uint32_t next_part(void) {
    batch_next++;
    return batch_next < jui_draw_batches(&drawing) ? jui_core_frame_batch : finish();
}

static uint32_t present(bool painted) {
    bool sent = core_atlas_announce() && send_viewport(&drawing.list.surface) && send_part();
    batch_drawn = painted && sent;
    return next_part();
}

static uint32_t fill(void) {
    fill_rounds++;
    if (fill_rounds < text_atlas_glyph_capacity && core_glyphs_fill(drawing.missing)) {
        return jui_core_frame_batch;
    }
    fill_rounds = 0;
    return present(paint());
}

static void request_regex(void) {
    static const char file[] = "regex";
    if (jui_eval_regex_missed()) {
        (void)host_catalog(file, sizeof file - 1);
    }
}

static uint32_t new_frame(void) {
    bool idle = !changed;
    changed = false;
    look_again = false;
    core_listener.frame(&engine);
    request_regex();
    if (idle && shown_known && jui_draw_digest(&engine) == shown_digest) {
        shown_known = core_publish_edit(&engine);
        return settle(false);
    }
    bool painted = paint();
    return painted && drawing.missing > 0 ? fill() : present(painted);
}

static void drop_outdated_frame(void) {
    if (engine.frame.applied && (batch_next != 0 || fill_rounds != 0)) {
        batch_next = 0;
        fill_rounds = 0;
        changed = true;
    }
}

uint32_t jui_web_frame(void) {
    drop_outdated_frame();
    if (batch_next != 0) {
        batch_drawn = jui_draw_batch(&drawing, &engine, batch_next) && send_part() && batch_drawn;
        return next_part();
    }
    if (fill_rounds != 0) {
        return fill();
    }
    return changed || look_again ? new_frame() : 0;
}

uint32_t jui_web_answered(void) {
    return jui_engine_answered(&engine);
}

uint32_t jui_web_wake_ms(void) {
    uint64_t wake = jui_engine_wake_at(&engine);
    if (wake == UINT64_MAX || wake <= engine.clock) {
        return 0;
    }
    uint64_t left = (wake - engine.clock + wake_rounding_us) / wake_us_per_ms;
    return jui_low_half(left < wake_ms_cap ? left : wake_ms_cap);
}

uint32_t jui_web_outbox(void) {
    return core_address(jui_engine_outbox(&engine).bytes);
}

uint32_t jui_web_outbox_take(void) {
    outbox_taken = jui_engine_outbox(&engine).length;
    jui_engine_outbox_clear(&engine);
    return outbox_taken;
}

uint32_t jui_web_commands(void) {
    return core_address(host_commands());
}

uint32_t jui_web_commands_take(void) {
    uint32_t count = host_command_count();
    host_commands_clear();
    return count;
}

static bool spans(const JuiWindow *window, const void *first, uint32_t count, uint32_t size) {
    uint64_t span = (uint64_t)count * size;
    return count == 0 || (span <= window->end && inside(window, core_address(first), jui_low_half(span)));
}

static bool text_inside(const JuiWindow *window, const char *text) {
    uint32_t start = core_address(text);
    if (text == 0 || !inside(window, start, 1)) {
        return false;
    }
    for (uint32_t length = 0; length < window->end - start; length++) {
        if (text[length] == 0) {
            return true;
        }
    }
    return false;
}

static bool texts_inside(const JuiWindow *window, const SdkPackage *package) {
    if (!spans(window, package->texts, package->text_count, sizeof package->texts[0])) {
        return false;
    }
    for (uint32_t i = 0; i < package->text_count; i++) {
        if (!text_inside(window, package->texts[i])) {
            return false;
        }
    }
    return true;
}

static bool placed(const JuiWindow *window, const SdkPackage *package) {
    bool parts = spans(window, package->components, package->component_count, sizeof(SdkComponent));
    bool functions = spans(window, package->functions, package->function_count, sizeof(SdkFunction));
    return parts && functions && texts_inside(window, package);
}

static bool register_regex(const JuiWindow *window, uint32_t descriptor) {
    const JuiRegexPart *part = 0;
    uintptr_t value = descriptor;
    memcpy(&part, &value, sizeof part);
    if (!inside(window, descriptor, sizeof *part) || part->mark != jui_regex_mark || part->test == 0) {
        return false;
    }
    jui_eval_regex_set(part);
    changed = true;
    (void)tell(core_package_added);
    return true;
}

static uint32_t register_package(const JuiWindow *window, uint32_t descriptor) {
    if (descriptor == 0 || !inside(window, descriptor, sizeof(SdkPackage))) {
        return jui_package_bounds;
    }
    const SdkPackage *package = 0;
    uintptr_t value = descriptor;
    memcpy(&package, &value, sizeof package);
    uint32_t status = placed(window, package) ? jui_engine_register(&engine, package) : jui_package_bounds;
    if (status == jui_package_ok) {
        jui_frame_package_window(&engine, package, window->start, window->end);
        changed = true;
        (void)tell(core_package_added);
    }
    return status;
}

uint32_t jui_web_package_register(uint32_t slot, uint32_t descriptor) {
    if (slot >= jui_core_package_slots) {
        return jui_package_slot;
    }
    const JuiWindow *window = &jui_core_windows[slot];
    return register_regex(window, descriptor) ? (uint32_t)jui_package_ok : register_package(window, descriptor);
}

uint32_t jui_web_digest(uint32_t part) {
    return jui_low_half(part == 0 ? engine.frame.digest : engine.frame.digest >> word_bits);
}

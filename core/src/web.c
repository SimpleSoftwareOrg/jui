#include <string.h>

#include "core/core.h"
#include "core/engine/engine.h"
#include "core/skin/skin.h"
#include "platform/web/host/host.h"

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
    byte_mask = 255
};

static _Alignas(8) uint8_t inbox[jui_core_inbox_bytes];
static JuiEngine engine;
static JuiReplay replay;
static uint32_t unrecorded;
static JuiA11yMirror mirror;
static struct render_instance instances[jui_core_instance_cap];
static struct render_list list;
static float viewport[viewport_floats];
static const uint8_t blank_texel = 0;
static uint32_t outbox_taken;
static bool changed = true;

static uint32_t low_word(uint64_t value) {
    uint32_t word = 0;
    for (uint32_t bit = 0; bit < word_bits; bit++) {
        word |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return word;
}

static uint32_t address(const void *pointer) {
    uintptr_t value = 0;
    memcpy(&value, &pointer, sizeof value);
    return value <= UINT32_MAX ? low_word(value) : 0;
}

const JuiReplay *jui_core_replay(void) {
    return &replay;
}

void jui_web_start(void) {
    jui_engine_init(&engine);
    jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash);
    jui_a11y_reset(&mirror);
    unrecorded = 0;
    bool sent = host_atlas(&blank_texel, 1, 1);
    changed = sent || changed;
}

uint8_t *jui_core_inbox(void) {
    return inbox;
}

uint32_t jui_web_inbox(void) {
    return address(inbox);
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
        unrecorded += host_catalog(text, name.length) ? 0 : 1;
        asked = true;
    }
    return asked;
}

static uint32_t apply_one(JuiBytes record) {
    unrecorded += jui_replay_note_record(&replay, record) ? 0 : 1;
    return jui_engine_apply(&engine, record) != jui_apply_ok ? 1u : 0u;
}

uint32_t jui_web_accept(uint32_t length) {
    uint32_t offset = 0;
    uint32_t count = 0;
    uint32_t refused = 0;
    uint32_t limit = length < sizeof inbox ? length : sizeof inbox;
    while (offset + records_header_bytes <= limit) {
        RecordsHeader header;
        memcpy(&header, inbox + offset, sizeof header);
        if (header.length < records_header_bytes || header.length > limit - offset) {
            break;
        }
        JuiBytes record = {inbox + offset, header.length};
        refused |= apply_one(record);
        offset += header.length;
        count++;
    }
    bool asked = request_catalogs();
    changed = changed || count > 0 || asked;
    return count | refused << jui_core_refused_bit;
}

static uint32_t clear_colour(void) {
    uint32_t colour = sdk_token(sdk_token_color_background);
    uint32_t red = colour >> red_shift & byte_mask;
    uint32_t green = colour >> green_shift & byte_mask;
    uint32_t blue = colour >> blue_shift & byte_mask;
    return red | green << blue_shift | blue << green_shift | (colour & byte_mask) << red_shift;
}

static struct render_surface surface_of(void) {
    uint32_t scale = engine.scale > 0 ? engine.scale : jui_scale_unit;
    struct render_surface surface = {sdk_width(engine.viewport) * scale / jui_scale_unit, sdk_height(engine.viewport) * scale / jui_scale_unit, 1, 1};
    return surface;
}

static bool send_viewport(const struct render_surface *surface) {
    viewport[viewport_width] = (float)surface->width;
    viewport[viewport_height] = (float)surface->height;
    viewport[viewport_inverse_width] = surface->width > 0 ? 1.0f / (float)surface->width : 0.0f;
    viewport[viewport_inverse_height] = surface->height > 0 ? 1.0f / (float)surface->height : 0.0f;
    return host_viewport(viewport);
}

uint32_t jui_web_frame(void) {
    if (!changed) {
        return 0;
    }
    changed = false;
    jui_engine_frame(&engine);
    unrecorded += jui_replay_note_digest(&replay, engine.frame.digest, jui_engine_outbox(&engine).length > 0) ? 0 : 1;
    struct render_surface surface = surface_of();
    render_list_reset(&list, instances, jui_core_instance_cap, &surface);
    bool painted = jui_skin_paint(&engine, &list);
    bool sent = send_viewport(&surface) && host_draw(instances, list.count, clear_colour());
    uint32_t update = jui_a11y_update(&mirror, &engine);
    bool told = update == 0 || host_a11y(mirror.bytes, update);
    changed = mirror.pending || !told;
    uint32_t again = changed ? jui_core_frame_again : 0;
    return (painted && sent ? jui_core_frame_drawn : 0) | again;
}

uint32_t jui_web_outbox(void) {
    return address(jui_engine_outbox(&engine).bytes);
}

uint32_t jui_web_outbox_take(void) {
    outbox_taken = jui_engine_outbox(&engine).length;
    jui_engine_outbox_clear(&engine);
    return outbox_taken;
}

uint32_t jui_web_commands(void) {
    return address(host_commands());
}

uint32_t jui_web_commands_take(void) {
    uint32_t count = host_command_count();
    host_commands_clear();
    return count;
}

static bool inside(const JuiWindow *window, uint32_t start, uint32_t size) {
    return start >= window->start && start <= window->end && size <= window->end - start;
}

static bool placed(const JuiWindow *window, const SdkPackage *package) {
    uint32_t components = address(package->components);
    uint64_t span = (uint64_t)package->component_count * sizeof(SdkComponent);
    return span <= window->end && inside(window, components, low_word(span));
}

uint32_t jui_web_package_register(uint32_t slot, uint32_t descriptor) {
    if (slot >= jui_core_package_slots) {
        return jui_package_slot;
    }
    const JuiWindow *window = &jui_core_windows[slot];
    if (descriptor == 0 || !inside(window, descriptor, sizeof(SdkPackage))) {
        return jui_package_bounds;
    }
    const SdkPackage *package = 0;
    uintptr_t value = descriptor;
    memcpy(&package, &value, sizeof package);
    return placed(window, package) ? jui_engine_register(&engine, package) : jui_package_bounds;
}

uint32_t jui_web_digest(uint32_t part) {
    return low_word(part == 0 ? engine.frame.digest : engine.frame.digest >> word_bits);
}

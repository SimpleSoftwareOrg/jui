#include <string.h>

#include "core/a11y/a11y.h"
#include "core/components/basic/basic.h"
#include "core/draw/draw.h"
#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/host/host.h"
#include "core/log/log.h"
#include "core/sdk/sdk.h"
#include "core/snapshot/snapshot.h"
#include "platform/native/driver/driver.h"
#include "platform/native/keys/keys.h"
#include "records/records.h"
#include "records/refusal.h"
#include "theme/theme_axes.h"

enum driver_constants {
    driver_error_bytes = 2048,
    driver_key_bytes = 128,
    driver_key_limit = 64,
    driver_pace_us = 8000
};

enum driver_log_defaults {
    driver_log_default_cap = 1,
    driver_log_default_text_bytes = 8192,
    driver_log_default_line_cap = 256,
    driver_log_default_line_bytes = 256,
    driver_log_cap_shift = 56,
    driver_log_text_shift = 32,
    driver_log_line_shift = 16
};

struct driver_state {
    JuiEngine engine;
    JuiDrawing drawing;
    JuiA11yMirror mirror;
    struct text_atlas atlas;
    struct render_list list;
    RecordsWriter errors;
    DriverReport report;
    const PackagesList *packages;
    JuiReplay replay;
    uint32_t outbox_sent;
    uint32_t frames;
    uint32_t tiles;
    bool more;
    bool painted;
    bool errors_out;
    bool editing;
    bool tapped;
    bool replaying;
    bool shown_known;
    RecordsPointer pointer;
    uint64_t shown_digest;
    uint64_t read_digest;
    _Alignas(records_align) uint8_t error_bytes[driver_error_bytes];
    _Alignas(records_align) uint8_t key_bytes[driver_key_bytes];
    struct render_instance storage[driver_part_capacity];
};

static struct driver_state driver;

_Static_assert(driver_part_limit == jui_draw_batch_limit, "the driver draws as many parts as the core counts");

static uint64_t driver_log_profile(void) {
    uint64_t caps = (uint64_t)(jui_log_cap ^ driver_log_default_cap);
    uint64_t text = (uint64_t)(jui_log_text_bytes ^ driver_log_default_text_bytes);
    uint64_t lines = (uint64_t)(jui_log_line_cap ^ driver_log_default_line_cap);
    uint64_t line = (uint64_t)(jui_log_line_bytes ^ driver_log_default_line_bytes);
    return (caps << driver_log_cap_shift) ^ (text << driver_log_text_shift) ^ (lines << driver_log_line_shift) ^ line;
}

bool driver_start(const PackagesList *list, DriverTheme theme) {
    jui_engine_init(&driver.engine);
    jui_a11y_reset(&driver.mirror);
    jui_replay_init(&driver.replay, records_layout_hash ^ sdk_abi_hash ^ driver_log_profile());
    records_writer_open(&driver.errors, driver.error_bytes, sizeof driver.error_bytes, 0);
    driver.packages = list;
    driver.report = (DriverReport){0};
    driver.outbox_sent = 0;
    driver.frames = 0;
    driver.more = false;
    driver.painted = false;
    driver.errors_out = false;
    driver.editing = false;
    driver.tapped = false;
    driver.pointer = (RecordsPointer){0};
    driver.replaying = false;
    driver.shown_known = false;
    driver.read_digest = 0;
    return jui_host_theme(theme.theme, theme.mode, theme.density);
}

bool driver_atlas(uint8_t *texels, int32_t side) {
    bool reset = text_atlas_reset(&driver.atlas, texels, side);
    jui_draw_open(&driver.drawing, &driver.atlas);
    driver.tiles = 0;
    driver.shown_known = false;
    driver.read_digest = 0;
    return reset;
}

struct text_atlas *driver_text_atlas(void) {
    return &driver.atlas;
}

struct render_list *driver_list(const struct render_surface *surface) {
    render_list_reset(&driver.list, driver.storage, driver_part_capacity, surface);
    driver.drawing.total = 0;
    return &driver.list;
}

static void apply_record(const uint8_t *bytes, uint32_t length) {
    if (driver.replaying && driver.engine.action_count > 0) {
        jui_engine_outbox_clear(&driver.engine);
    }
    JuiBytes record = {bytes, length};
    (void)jui_replay_note_record(&driver.replay, record);
    JuiApplyStatus status = jui_engine_apply(&driver.engine, record);
    if (status != jui_apply_ok) {
        RecordsHeader header;
        memcpy(&header, bytes, sizeof header);
        driver.report.refused++;
        driver.report.refused_kind = header.kind;
        driver.report.refused_status = status;
        (void)records_refusal(&driver.errors, bytes, length, records_code_validation_failed);
    }
}

static void apply_written(RecordsWriter *writer) {
    uint32_t length = records_writer_finish(writer);
    if (length > 0) {
        apply_record(driver.key_bytes, length);
    }
}

void driver_begin(uint64_t micros, uint64_t wall) {
    const struct text_unknown *unknown = &driver.drawing.unknown;
    jui_engine_signs_unknown(&driver.engine, unknown->owner, unknown->signs, unknown->count);
    RecordsWriter writer;
    records_writer_open(&writer, driver.key_bytes, sizeof driver.key_bytes, 0);
    RecordsFrame *record = records_writer_start(&writer, records_kind_frame, RECORDS_NONE);
    if (record != NULL) {
        record->time = micros;
        record->wall = wall;
        record->frame = driver.frames;
        apply_written(&writer);
    }
}

static void press_keys(uint32_t code, uint32_t count) {
    for (uint32_t i = 0; i < count && i < driver_key_limit; i++) {
        RecordsWriter writer;
        records_writer_open(&writer, driver.key_bytes, sizeof driver.key_bytes, 0);
        RecordsKey *record = records_writer_start(&writer, records_kind_key, RECORDS_NONE);
        if (record == NULL) {
            return;
        }
        record->phase = records_key_down;
        record->code = code;
        apply_written(&writer);
    }
}

static void keep_pressed(const RecordsPointer *pointer) {
    if (pointer->phase == records_pointer_down || pointer->phase == records_pointer_move) {
        driver.pointer = *pointer;
    }
}

void driver_input(const uint8_t *bytes, uint32_t length) {
    RecordsHeader header;
    memcpy(&header, bytes, sizeof header);
    if (header.kind == records_kind_text && length >= sizeof(RecordsText)) {
        RecordsText text;
        memcpy(&text, bytes, sizeof text);
        if (text.phase == records_text_delete_surrounding) {
            press_keys(records_key_named_base + platform_key_backspace, text.cursor_start);
            press_keys(records_key_named_base + platform_key_delete, text.cursor_end);
            return;
        }
    } else if (header.kind == records_kind_pointer && length >= sizeof(RecordsPointer)) {
        RecordsPointer pointer;
        memcpy(&pointer, bytes, sizeof pointer);
        driver.tapped = driver.tapped || pointer.phase == records_pointer_up;
        keep_pressed(&pointer);
    } else if (header.kind == records_kind_a11y_action && length >= sizeof(RecordsA11yAction)) {
        RecordsA11yAction asked;
        memcpy(&asked, bytes, sizeof asked);
        driver.tapped = driver.tapped || asked.action == records_a11y_activate;
    }
    apply_record(bytes, length);
}

uint32_t driver_records(const uint8_t *bytes, uint32_t length) {
    uint32_t offset = 0;
    for (uint32_t size = records_check(bytes, length); size > 0; size = records_check(bytes + offset, length - offset)) {
        apply_record(bytes + offset, size);
        offset += size;
        driver.report.applied++;
    }
    return offset;
}

static void settle(void) {
    JuiBytes name = {0, 0};
    uint32_t before = driver.report.registered;
    for (PackagesVerdict verdict = packages_settle(&driver.engine, driver.packages, &driver.errors, &name); verdict != packages_idle;
         verdict = packages_settle(&driver.engine, driver.packages, &driver.errors, &name)) {
        uint32_t kept = name.length < driver_name_bytes ? name.length : driver_name_bytes - 1u;
        memcpy(driver.report.catalog, name.bytes, kept);
        driver.report.catalog[kept] = 0;
        driver.report.registered += verdict == packages_registered ? 1u : 0u;
        driver.report.unlinked += verdict == packages_registered ? 0u : 1u;
    }
    if (driver.report.registered != before) {
        (void)jui_snapshot_note_packages(&driver.engine, &driver.replay);
    }
}

static uint64_t hold_at(void) {
    uint64_t due = jui_engine_hold_at(&driver.engine);
    return due > driver.pointer.time ? due : UINT64_MAX;
}

static uint64_t wake_at(void) {
    uint64_t wake = jui_engine_wake_at(&driver.engine);
    return hold_at() < wake ? hold_at() : wake;
}

static void still_down(void) {
    if (hold_at() <= driver.engine.clock) {
        driver.pointer.phase = records_pointer_move;
        driver.pointer.time = driver.engine.clock;
        memcpy(driver.key_bytes, &driver.pointer, sizeof driver.pointer);
        apply_record(driver.key_bytes, sizeof driver.pointer);
    }
}

void driver_frame(void) {
    if (!driver.replaying) {
        still_down();
        settle();
        jui_snapshot_frame(&driver.engine, &driver.replay);
    } else {
        jui_engine_frame(&driver.engine);
    }
    driver.frames++;
    driver.more = false;
    driver.painted = false;
}

void driver_font_noted(uint32_t file, const uint8_t *bytes, uint32_t size) {
    bool system = file == jui_font_noto_fallback || file == jui_font_roboto_fallback;
    uint32_t slot = system ? (uint32_t)driver_font_system_slot : file % driver_font_system_slot;
    jui_replay_set_font(&driver.replay, slot, render_digest(driver.replay.header.fonts[slot], bytes, size));
}

const JuiReplay *driver_replay(void) {
    return &driver.replay;
}

void driver_bind(uint32_t mask) {
    driver.replaying = true;
    if (packages_bind(&driver.engine, driver.packages, mask) > 0) {
        (void)jui_snapshot_note_packages(&driver.engine, &driver.replay);
    }
}

void driver_snapshot_passed(const JuiReplayEntry *entry) {
    jui_snapshot_passed(&driver.engine, entry);
}

bool driver_snapshot(const JuiReplayEntry *entry) {
    return jui_snapshot_apply(&driver.engine, entry) == jui_snapshot_ok;
}

JuiBytes driver_outgoing(void) {
    driver.errors_out = driver.errors.used > 0;
    if (driver.errors_out) {
        JuiBytes errors = {driver.error_bytes, driver.errors.used};
        return errors;
    }
    JuiBytes outbox = jui_engine_outbox(&driver.engine);
    JuiBytes rest = {outbox.bytes + driver.outbox_sent, outbox.length - driver.outbox_sent};
    return rest;
}

static void errors_sent(uint32_t used) {
    memmove(driver.error_bytes, driver.error_bytes + used, driver.errors.used - used);
    driver.errors.used -= used;
}

void driver_sent(uint32_t used) {
    driver.report.sent += used;
    if (driver.errors_out) {
        errors_sent(used);
        return;
    }
    driver.outbox_sent += used;
    JuiBytes outbox = jui_engine_outbox(&driver.engine);
    if (driver.outbox_sent == outbox.length && outbox.length > 0) {
        jui_engine_outbox_clear(&driver.engine);
        driver.outbox_sent = 0;
    }
}

const struct render_list *driver_paint(bool settle_glyphs) {
    uint32_t unknown = driver.drawing.unknown.count;
    bool painted = settle_glyphs ? jui_draw_settle(&driver.drawing, &driver.engine, driver.storage, driver_part_capacity)
                                 : jui_draw_frame(&driver.drawing, &driver.engine, driver.storage, driver_part_capacity);
    driver.more = driver.more || (unknown == 0 && driver.drawing.unknown.count > 0);
    driver.painted = true;
    driver.shown_known = painted && driver.drawing.missing == 0;
    driver.shown_digest = jui_draw_digest(&driver.engine);
    uint32_t total = driver.drawing.total;
    driver.report.missing = driver.drawing.missing;
    driver.report.dropped = total > driver_frame_capacity ? total - driver_frame_capacity : 0;
    driver.list = driver.drawing.list;
    return &driver.list;
}

uint32_t driver_parts(void) {
    uint32_t parts = jui_draw_batches(&driver.drawing);
    return parts > 0 ? parts : 1;
}

const struct render_list *driver_part(uint32_t part) {
    bool painted = part == 0 && driver.drawing.list.first == 0;
    if (part >= driver_parts() || (!painted && !jui_draw_batch(&driver.drawing, &driver.engine, part))) {
        return NULL;
    }
    driver.list = driver.drawing.list;
    return &driver.list;
}

bool driver_tile(struct text_atlas_upload *tile) {
    while (driver.tiles < driver_tiles_per_frame && driver.drawing.missing > 0) {
        if (text_atlas_step(&driver.atlas, 1) == 0) {
            return false;
        }
        driver.tiles++;
        if (text_atlas_take_upload(&driver.atlas, tile)) {
            driver.report.tiles++;
            return true;
        }
    }
    return false;
}

static bool upload_slab(DriverUpload upload) {
    struct text_atlas_upload tile;
    bool uploaded = true;
    driver.tiles = 0;
    while (driver_tile(&tile)) {
        uploaded = upload(&tile) && uploaded;
    }
    return uploaded && driver.tiles > 0;
}

const struct render_list *driver_paint_whole(DriverUpload upload) {
    const struct render_list *list = driver_paint(false);
    for (uint32_t round = 0; round < jui_draw_glyph_rounds && driver.drawing.missing > 0 && upload_slab(upload); round++) {
        list = driver_paint(false);
    }
    driver.tiles = 0;
    return list;
}

bool driver_tiles_done(void) {
    bool made = driver.tiles > 0;
    text_atlas_next_frame(&driver.atlas);
    driver.tiles = 0;
    driver.more = made && driver.drawing.missing > 0;
    return driver.more;
}

const uint8_t *driver_access(uint32_t *length) {
    *length = jui_a11y_update(&driver.mirror, &driver.engine);
    if (*length > 0) {
        memcpy(&driver.report.nodes, driver.mirror.bytes, sizeof driver.report.nodes);
    }
    return driver.mirror.bytes;
}

uint32_t driver_keyboard(void) {
    bool editing = jui_frame_wants_keyboard(&driver.engine);
    bool changed = editing != driver.editing || (editing && driver.tapped);
    driver.editing = editing;
    driver.tapped = false;
    if (!changed) {
        return driver_keyboard_keep;
    }
    return editing ? driver_keyboard_show : driver_keyboard_hide;
}

uint64_t driver_next_at(bool can_show) {
    uint64_t clock = driver.engine.clock;
    uint64_t wake = driver.more || driver.mirror.pending ? clock : wake_at();
    if (wake > clock) {
        return wake;
    }
    if (!can_show) {
        return UINT64_MAX;
    }
    return driver.painted ? clock : clock + driver_pace_us;
}

bool driver_still(void) {
    return driver.shown_known && jui_draw_digest(&driver.engine) == driver.shown_digest;
}

uint32_t driver_cursor(void) {
    return jui_engine_cursor(&driver.engine);
}

uint64_t driver_digest(void) {
    return driver.engine.frame.digest;
}

DriverReport driver_report(void) {
    return driver.report;
}

uint32_t driver_texts(void) {
    return driver.engine.frame.draw_count;
}

JuiBytes driver_text(uint32_t index) {
    const JuiDraw *draw = &driver.engine.frame.draws[index];
    return draw->kind == jui_draw_text ? jui_engine_draw_text(&driver.engine, draw) : (JuiBytes){0, 0};
}

bool driver_text_new(void) {
    if (driver.engine.frame.applied) {
        return false;
    }
    bool changed = driver.read_digest != driver.engine.frame.digest;
    driver.read_digest = driver.engine.frame.digest;
    return changed;
}

uint32_t driver_requests(void) {
    return jui_engine_take_requests(&driver.engine);
}

JuiSaveChunk driver_save_take(void) {
    return jui_engine_save_take(&driver.engine);
}

JuiRouteChange driver_route_take(void) {
    return jui_engine_route_take(&driver.engine);
}

JuiBytes driver_clip(void) {
    JuiBytes clip = {driver.engine.clip, driver.engine.clip_length};
    return clip;
}

bool driver_edit_state(JuiEditState *state, uint32_t *field) {
    bool focused = jui_frame_edit_state(&driver.engine, state);
    *field = focused ? driver.engine.focus.row : jui_row_none;
    return focused;
}

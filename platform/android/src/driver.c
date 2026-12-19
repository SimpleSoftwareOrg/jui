#include <string.h>

#include "core/a11y/a11y.h"
#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/draw/draw.h"
#include "core/host/host.h"
#include "internal.h"
#include "platform/android/packages/packages.h"
#include "theme/theme_axes.h"

enum driver_constants {
    driver_error_bytes = 2048,
    driver_key_bytes = 128,
    driver_read_rounds = 8,
    driver_key_limit = 64,
    driver_usage_backspace = 0x2a,
    driver_usage_delete = 0x4c
};

struct driver_state {
    JuiEngine engine;
    JuiDrawing drawing;
    JuiA11yMirror mirror;
    RecordsWriter errors;
    uint32_t outbox_sent;
    uint32_t frames;
    bool editing;
    bool tapped;
    bool fonts_given;
    _Alignas(records_align) uint8_t error_bytes[driver_error_bytes];
    _Alignas(records_align) uint8_t key_bytes[driver_key_bytes];
    _Alignas(records_align) uint8_t incoming[records_cap_record_bytes];
};

static struct driver_state driver;

void driver_start(void) {
    jui_engine_init(&driver.engine);
    if (!jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE)) {
        android_note("material theme refused", 0, 0);
    }
    if (!android_atlas_renew()) {
        android_note("text atlas refused", android_atlas_side, 0);
    }
    jui_draw_open(&driver.drawing, android_atlas());
    jui_a11y_reset(&driver.mirror);
    driver.fonts_given = false;
    records_writer_open(&driver.errors, driver.error_bytes, sizeof driver.error_bytes, 0);
    driver.outbox_sent = 0;
    driver.frames = 0;
    driver.editing = false;
    driver.tapped = false;
}

static void apply_record(const uint8_t *bytes, uint32_t length) {
    JuiBytes record = {bytes, length};
    JuiApplyStatus status = jui_engine_apply(&driver.engine, record);
    if (status != jui_apply_ok) {
        RecordsHeader header;
        memcpy(&header, bytes, sizeof header);
        android_note("record refused by the core, kind and status", header.kind, status);
    }
}

static void stamp_frame(void) {
    RecordsWriter writer;
    records_writer_open(&writer, driver.key_bytes, sizeof driver.key_bytes, 0);
    RecordsFrame *record = records_writer_start(&writer, records_kind_frame, RECORDS_NONE);
    if (record == NULL) {
        return;
    }
    record->time = android_now_micros();
    record->wall = android_wall_millis();
    record->frame = driver.frames;
    uint32_t length = records_writer_finish(&writer);
    if (length > 0) {
        apply_record(driver.key_bytes, length);
    }
}

static void press_key(uint32_t usage) {
    RecordsWriter writer;
    records_writer_open(&writer, driver.key_bytes, sizeof driver.key_bytes, 0);
    RecordsKey *record = records_writer_start(&writer, records_kind_key, RECORDS_NONE);
    if (record == NULL) {
        return;
    }
    record->phase = records_key_down;
    record->code = usage;
    uint32_t length = records_writer_finish(&writer);
    if (length > 0) {
        apply_record(driver.key_bytes, length);
    }
}

static void press_keys(uint32_t usage, uint32_t count) {
    for (uint32_t i = 0; i < count && i < driver_key_limit; i++) {
        press_key(usage);
    }
}

static void apply_text(const uint8_t *bytes, uint32_t length) {
    RecordsText text;
    memcpy(&text, bytes, sizeof text);
    bool inside = text.text.offset <= length && text.text.length <= length - text.text.offset;
    android_note_text("text record to the core", bytes + (inside ? text.text.offset : 0u), inside ? text.text.length : 0u, text.phase);
    if (text.phase == input_text_delete_surrounding) {
        press_keys(driver_usage_backspace, text.cursor_start);
        press_keys(driver_usage_delete, text.cursor_end);
        return;
    }
    apply_record(bytes, length);
}

static void apply_pointer(const uint8_t *bytes, uint32_t length) {
    RecordsPointer pointer;
    memcpy(&pointer, bytes, sizeof pointer);
    driver.tapped = driver.tapped || pointer.phase == records_pointer_up;
    apply_record(bytes, length);
}

void driver_input(const uint8_t *bytes, uint32_t length) {
    RecordsHeader header;
    memcpy(&header, bytes, sizeof header);
    if (header.kind == records_kind_text && length >= sizeof(RecordsText)) {
        apply_text(bytes, length);
    } else if (header.kind == records_kind_pointer && length >= sizeof(RecordsPointer)) {
        apply_pointer(bytes, length);
    } else {
        apply_record(bytes, length);
    }
}

static uint32_t apply_batch(uint32_t length) {
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < length;) {
        uint32_t size = records_check(driver.incoming + offset, length - offset);
        if (size == 0) {
            return count;
        }
        apply_record(driver.incoming + offset, size);
        offset += size;
        count++;
    }
    return count;
}

static uint32_t take_records(void) {
    RecordsRing *ring = android_agent_records();
    uint32_t count = 0;
    for (uint32_t round = 0; round < driver_read_rounds; round++) {
        uint32_t length = records_ring_read(ring, driver.incoming, sizeof driver.incoming);
        if (length == 0) {
            return count;
        }
        count += apply_batch(length);
    }
    return count;
}

static void send_errors(void) {
    if (driver.errors.used == 0) {
        return;
    }
    if (!records_ring_write(android_agent_actions(), driver.error_bytes, driver.errors.used)) {
        android_note("error records dropped, bytes", driver.errors.used, 0);
    }
    records_writer_open(&driver.errors, driver.error_bytes, sizeof driver.error_bytes, driver.errors.sequence);
}

static void settle(void) {
    JuiBytes name = {0, 0};
    for (PackagesVerdict verdict = packages_settle(&driver.engine, &packages_of_app, &driver.errors, &name); verdict != packages_idle;
         verdict = packages_settle(&driver.engine, &packages_of_app, &driver.errors, &name)) {
        bool linked = verdict == packages_registered;
        android_note_text(linked ? "catalog package registered" : "catalog not linked, refused with CATALOG_NOT_FOUND", name.bytes, name.length,
                          verdict);
    }
    send_errors();
}

static void send_outbox(void) {
    JuiBytes outbox = jui_engine_outbox(&driver.engine);
    RecordsRing *ring = android_agent_actions();
    uint32_t place = driver.outbox_sent;
    uint32_t size = records_check(outbox.bytes + place, outbox.length - place);
    while (size > 0 && records_ring_write(ring, outbox.bytes + place, size)) {
        place += size;
        size = records_check(outbox.bytes + place, outbox.length - place);
    }
    driver.outbox_sent = place;
    if (place == outbox.length && place > 0) {
        android_note("action records sent, bytes", place, 0);
        jui_engine_outbox_clear(&driver.engine);
        driver.outbox_sent = 0;
    }
}

static bool field_focused(void) {
    const JuiEngine *engine = &driver.engine;
    uint32_t row = engine->focus.row;
    if (row == jui_row_none) {
        return false;
    }
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    return basic && jui_component_kind(&engine->tables, row) == jui_basic_text_field;
}

static void follow_focus(void) {
    bool editing = field_focused();
    if (editing != driver.editing || (editing && driver.tapped)) {
        android_ime_request(editing);
    }
    driver.editing = editing;
    driver.tapped = false;
}

static void give_fonts(void) {
    if (driver.fonts_given || !android_fonts_ready()) {
        return;
    }
    driver.fonts_given = true;
    android_note("font chunks handed to the core, of", android_fonts_to_core(), android_chunk_count);
}

static void paint(struct render_list *list) {
    struct render_surface window = list->surface;
    bool painted = jui_draw_settle(&driver.drawing, &driver.engine, list->items, list->capacity);
    *list = driver.drawing.list;
    list->surface.width = window.width;
    list->surface.height = window.height;
    if (!painted) {
        android_note("core paint incomplete, glyphs missing and refused", driver.drawing.missing, list->refused);
    }
}

void driver_begin(void) {
    stamp_frame();
}

static void tell_access(void) {
    if (!android_access_ready()) {
        return;
    }
    uint32_t length = jui_a11y_update(&driver.mirror, &driver.engine);
    if (length > 0) {
        uint32_t count = 0;
        memcpy(&count, driver.mirror.bytes, sizeof count);
        android_note("accessibility update, nodes and bytes", count, length);
        android_access_push(driver.mirror.bytes, length);
    }
}

bool driver_build(struct render_list *list) {
    uint32_t applied = take_records();
    settle();
    give_fonts();
    jui_engine_frame(&driver.engine);
    send_outbox();
    paint(list);
    tell_access();
    follow_focus();
    driver.frames++;
    if (applied > 0) {
        android_note("core frame, records applied and instances", applied, list->count);
    }
    return records_ring_readable(android_agent_records()) > 0 || driver.mirror.pending;
}

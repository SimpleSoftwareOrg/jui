#include "month_kit.h"

#include <stdio.h>
#include <string.h>

#include "core/frame/names.h"
#include "packages/form/form.h"
#include "records/records.h"

enum {
    form_slot = 1, calendar_type = 4, buffer_bytes = 512, program_bytes = 128, entry_cap = 100,
    slot_time = 2, slot_state = 3, slot_tone = 5, slot_main = 6, slot_entry_action = 8,
    slot_cal_value = 0, slot_cal_month = 2, slot_cal_action = 6, slot_cal_today = 11,
    label_room = 12, style_bits = 0xff, id_bytes = sizeof(uint32_t), cell_gap = 2, tone_mask = 7
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
JuiEngine month_engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t current_component;
static uint32_t child_ids[entry_cap];
static uint32_t child_count;
static uint32_t viewport_width;
static uint32_t viewport_height;

static uint32_t length_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static void open_record(RecordsWriter *writer) {
    sequence++;
    records_writer_open(writer, buffer, buffer_bytes, sequence);
}

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
}

void month_set_viewport(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    viewport_width = width;
    viewport_height = height;
    open_record(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
    open_record(&writer);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->scheme = records_scheme_dark;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = scale & UINT16_MAX;
    apply(&writer);
}

void month_start_calendar(uint32_t width, uint32_t scale) {
    RecordsWriter writer;
    sequence = 0;
    child_count = 0;
    jui_engine_init(&month_engine);
    open_record(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, length_of(form_id));
    apply(&writer);
    (void)jui_engine_register(&month_engine, form_package());
    open_record(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    month_set_viewport(width, 900, scale);
}

void month_add_component(uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    current_component = slot;
    open_record(&writer);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, length_of(name));
    apply(&writer);
}

void month_prop_text(uint32_t key, const char *text) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, length_of(text));
    apply(&writer);
}

void month_prop_number(uint32_t key, int32_t value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_number;
    record->number = value;
    apply(&writer);
}

void month_use_root(void) {
    current_component = 0;
}

static void prop_bool(uint32_t key, bool value) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    apply(&writer);
}

static void prop_program(uint32_t key, uint32_t flags, const uint8_t *program, uint32_t length) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->flags |= flags;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

void month_prop_bind(uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, length_of(path));
    prop_program(key, 0, program, records_program_finish(&program_writer, program, sizeof program));
}

static void prop_action(uint32_t key, const char *name) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)name, length_of(name));
    records_program_emit(&program_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    prop_program(key, records_property_event, program, length);
}

void month_data_text(const char *path, const char *text) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_string;
    record->path = records_writer_tail(&writer, path, length_of(path));
    record->text = records_writer_tail(&writer, text, length_of(text));
    apply(&writer);
}

void month_data_list(const char *path) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_array;
    record->path = records_writer_tail(&writer, path, length_of(path));
    apply(&writer);
}

static void add_entry_extras(const char *label, MonthEntry spec) {
    if (spec.time != 0) {
        month_prop_text(slot_time, spec.time);
    }
    if (spec.state != 0) {
        month_prop_text(slot_state, spec.state);
    }
    if (spec.tone != 0) {
        month_prop_text(slot_tone, spec.tone);
    }
    if (spec.main) {
        prop_bool(slot_main, true);
    }
    if (spec.acts) {
        prop_action(slot_entry_action, label);
    }
}

void month_attach(uint32_t slot) {
    child_ids[child_count] = slot;
    child_count++;
}

void month_add_entry(uint32_t slot, MonthEntry spec) {
    char label[label_room];
    (void)snprintf(label, sizeof label, "e%02u", slot);
    month_add_component(slot, month_entry_type, label);
    month_prop_text(month_entry_day, spec.day);
    month_prop_text(month_entry_text, spec.text);
    add_entry_extras(label, spec);
    month_attach(slot);
}

void month_attach_children(void) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = 0;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = child_count;
    children->key_name = records_writer_tail(&writer, "children", 8);
    children->list = records_writer_tail(&writer, child_ids, child_count * id_bytes);
    apply(&writer);
}

void month_setup_root(const char *day, const char *month, const char *today) {
    month_add_component(0, calendar_type, "root");
    month_data_text("/day", day);
    month_data_text("/month", month);
    month_prop_bind(slot_cal_value, "/day");
    month_prop_bind(slot_cal_month, "/month");
    prop_action(slot_cal_action, "pick_day");
    if (today != 0) {
        month_prop_text(slot_cal_today, today);
    }
}

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = phase;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&month_engine);
}

void month_tap_point(uint32_t left, uint32_t top) {
    send_pointer(records_pointer_down, left, top);
    send_pointer(records_pointer_up, left, top);
}

void month_set_device(uint32_t device) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->device = device;
    apply(&writer);
    jui_engine_frame(&month_engine);
}

void month_send_named(uint32_t named) {
    RecordsWriter writer;
    open_record(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + named;
    apply(&writer);
    jui_engine_frame(&month_engine);
}

uint32_t month_focused_node(void) {
    const JuiFrame *frame = &month_engine.frame;
    uint32_t index = jui_row_none;
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == month_engine.focus.row && frame->targets[i].item == month_engine.focus.item) {
            index = frame->targets[i].node;
        }
    }
    return index;
}

uint32_t month_node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&month_engine.tables, slot);
    for (uint32_t node = 0; node < month_engine.frame.nodes; node++) {
        if (month_engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

const JuiA11yRow *month_cell_at(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell && entry->row == row && entry->column == column) {
            return entry;
        }
    }
    return 0;
}

JuiBytes month_row_name(const JuiA11yRow *entry) {
    return jui_frame_name(&month_engine, entry->node, entry->text_offset, entry->text_length);
}

bool month_has_bytes(JuiBytes haystack, const char *needle) {
    uint32_t length = length_of(needle);
    for (uint32_t i = 0; i + length <= haystack.length; i++) {
        if (memcmp(haystack.bytes + i, needle, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool same_words(JuiBytes name, const char *expected) {
    return name.length == length_of(expected) && memcmp(name.bytes, expected, name.length) == 0;
}

static bool inside_cell(const JuiA11yRow *cell, SdkPoint where) {
    uint32_t left = sdk_left(cell->point);
    uint32_t top = sdk_top(cell->point);
    return sdk_left(where) >= left && sdk_left(where) < left + sdk_width(cell->size) && sdk_top(where) >= top && sdk_top(where) < top + sdk_height(cell->size);
}

static const JuiDraw *drawn_text(const char *needle) {
    uint32_t length = length_of(needle);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        JuiBytes text = draw->kind == jui_draw_text ? jui_frame_words(&month_engine.frame, draw) : (JuiBytes){0, 0};
        if (text.length == length && memcmp(text.bytes, needle, length) == 0) {
            return draw;
        }
    }
    return 0;
}

bool month_draw_contains(const char *needle) {
    return drawn_text(needle) != 0;
}

static const JuiDraw *cell_text_of(const JuiA11yRow *cell, const char *needle) {
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool inside = inside_cell(cell, draw->point) && draw->kind == jui_draw_text;
        if (inside && same_words(jui_frame_words(&month_engine.frame, draw), needle)) {
            return draw;
        }
    }
    return 0;
}

uint32_t month_style_of(const JuiA11yRow *cell, const char *needle) {
    const JuiDraw *draw = cell_text_of(cell, needle);
    return draw != 0 ? draw->style & style_bits : UINT32_MAX;
}

uint32_t month_tone_of(const JuiA11yRow *cell, const char *needle) {
    const JuiDraw *draw = cell_text_of(cell, needle);
    return draw != 0 ? (draw->style >> sdk_text_tone_shift) & tone_mask : UINT32_MAX;
}

uint32_t month_top_of(const char *needle) {
    const JuiDraw *draw = drawn_text(needle);
    return draw != 0 ? sdk_top(draw->point) : 0;
}

static bool draw_inside_cell(const JuiA11yRow *cell, const JuiDraw *draw) {
    SdkPoint where = draw->point;
    if (draw->kind == jui_draw_stroke && draw->text_offset < month_engine.frame.point_count) {
        SdkPoint point = month_engine.frame.points[draw->text_offset];
        where = sdk_point(sdk_left(point) / (uint32_t)sdk_path_unit, sdk_top(point) / (uint32_t)sdk_path_unit);
    }
    return inside_cell(cell, where);
}

bool month_draw_inside(const JuiA11yRow *cell, uint32_t kind) {
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind == kind && draw_inside_cell(cell, draw)) {
            return true;
        }
    }
    return false;
}

bool month_has_rect(const JuiA11yRow *cell, uint32_t style) {
    return month_rect_count(cell, style) != 0;
}

uint32_t month_rect_count(const JuiA11yRow *cell, uint32_t style) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == style && inside_cell(cell, draw->point)) {
            count++;
        }
    }
    return count;
}

bool month_rect_away(const JuiA11yRow *cell, uint32_t style) {
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    uint32_t right = left + sdk_width(cell->size), bottom = top + sdk_height(cell->size);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind != jui_draw_rect || draw->style != style || !inside_cell(cell, draw->point)) {
            continue;
        }
        uint32_t across = sdk_left(draw->point), down = sdk_top(draw->point);
        uint32_t end = across + sdk_width(draw->size), base = down + sdk_height(draw->size);
        if (across >= left + cell_gap && down >= top && end <= right - cell_gap && base < bottom) {
            return true;
        }
    }
    return false;
}

bool month_text_fits(const JuiA11yRow *cell) {
    uint32_t left = sdk_left(cell->point), right = left + sdk_width(cell->size);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind == jui_draw_text && inside_cell(cell, draw->point)) {
            uint32_t edge = sdk_left(draw->point);
            if (edge < left || edge + sdk_width(draw->size) > right) {
                return false;
            }
        }
    }
    return true;
}

bool month_has_icon(const JuiA11yRow *cell) {
    return month_draw_inside(cell, jui_draw_icon);
}

bool month_cell_reads(uint32_t row, uint32_t column, const char *expected) {
    const JuiA11yRow *cell = month_cell_at(row, column);
    return cell != 0 && same_words(month_row_name(cell), expected);
}

bool month_entry_reads(uint32_t index, uint32_t role, const char *expected) {
    if (index >= month_engine.frame.a11y_count) {
        return false;
    }
    const JuiA11y *item = &month_engine.frame.a11y[index];
    JuiBytes name = jui_frame_name(&month_engine, item->node, item->text_offset, item->text_length);
    return item->role == role && (expected == 0 || same_words(name, expected));
}

void month_start_boxes(const char *day, const char *today) {
    month_start_calendar(390, 100);
    month_setup_root(day, "2027-01", today);
    month_prop_number(month_days, 2);
}

void month_add_main(uint32_t slot, const char *day, const char *text) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, 0, true, false});
}

void month_add_side(uint32_t slot, const char *day, const char *text, const char *tone) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, tone, false, false});
}

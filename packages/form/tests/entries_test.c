#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1, calendar_type = 4, entry_type = 8, buffer_bytes = 512,
    program_bytes = 128, cell_cap = 32, entry_cap = 64, slot_day = 0,
    slot_text = 1, slot_time = 2, slot_state = 3, slot_icon = 4, slot_tone = 5,
    slot_main = 6, slot_entry_action = 8, slot_cal_value = 0, slot_cal_month = 2,
    slot_cal_action = 6, slot_cal_today = 11, slot_cal_empty = 12,
    decimal_base = 10, test_days = 31, test_entries = 60, wide_columns = 7,
    wide_factor = 8
};

typedef struct {
    const char *day; const char *text; const char *time;
    const char *state; const char *tone; bool main; bool acts;
} EntrySpec;

typedef struct {
    uint32_t row; uint32_t column; SdkPoint point; SdkSize size;
} CellBox;

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t current_component;
static uint32_t child_ids[entry_cap];
static uint32_t child_count;
static CellBox saved_cells[cell_cap];

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void set_viewport(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPreferences *prefs = records_writer_start(&writer, records_kind_preferences, 0);
    prefs->scheme = records_scheme_dark;
    prefs->contrast = records_contrast_normal;
    prefs->motion = records_motion_full;
    prefs->text_scale = (uint16_t)scale;
    apply(&writer);
}

static void start_calendar(uint32_t width, uint32_t scale) {
    RecordsWriter writer;
    sequence = 0;
    child_count = 0;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    set_viewport(width, 900, scale);
}

static void add_component(uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    current_component = slot;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void prop_text(uint32_t key, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void prop_bool(uint32_t key, bool value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    apply(&writer);
}

static void prop_program(uint32_t key, uint32_t flags, const uint8_t *program, uint32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->flags |= flags;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void prop_bind(uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    prop_program(key, 0, program, records_program_finish(&program_writer, program, sizeof program));
}

static void prop_action(uint32_t key, const char *name) {
    uint8_t program[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_emit(&program_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    prop_program(key, records_property_event, program, length);
}

static void data_text(const char *path, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_string;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void add_entry_extras(const char *label, EntrySpec spec) {
    if (spec.time != 0) { prop_text(slot_time, spec.time); }
    if (spec.state != 0) { prop_text(slot_state, spec.state); }
    if (spec.tone != 0) { prop_text(slot_tone, spec.tone); }
    if (spec.main) { prop_bool(slot_main, true); }
    if (spec.acts) { prop_action(slot_entry_action, label); }
}

static void add_entry(uint32_t slot, EntrySpec spec) {
    char label[4] = {'e', (char)('0' + slot / decimal_base), (char)('0' + slot % decimal_base), 0};
    add_component(slot, entry_type, label);
    prop_text(slot_day, spec.day);
    prop_text(slot_text, spec.text);
    add_entry_extras(label, spec);
    child_ids[child_count++] = slot;
}

static void attach_children(void) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = 0;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = child_count;
    children->key_name = records_writer_tail(&writer, "children", 8);
    children->list = records_writer_tail(&writer, child_ids, child_count * (uint32_t)sizeof child_ids[0]);
    apply(&writer);
}

static void setup_root(const char *day, const char *month, const char *today) {
    add_component(0, calendar_type, "root");
    data_text("/day", day);
    data_text("/month", month);
    prop_bind(slot_cal_value, "/day");
    prop_bind(slot_cal_month, "/month");
    prop_action(slot_cal_action, "pick_day");
    if (today != 0) {
        prop_text(slot_cal_today, today);
    }
}

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = phase;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void tap_point(uint32_t left, uint32_t top) {
    send_pointer(records_pointer_down, left, top);
    send_pointer(records_pointer_up, left, top);
}

static const JuiA11yRow *cell_at(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell && entry->row == row && entry->column == column) {
            return entry;
        }
    }
    return 0;
}

static JuiBytes row_name(const JuiA11yRow *entry) {
    return jui_frame_name(&engine, entry->node, entry->text_offset, entry->text_length);
}

static bool has_bytes(JuiBytes haystack, const char *needle) {
    uint32_t length = (uint32_t)strlen(needle);
    for (uint32_t i = 0; i + length <= haystack.length; i++) {
        if (memcmp(haystack.bytes + i, needle, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool draw_contains(const char *needle) {
    uint32_t length = (uint32_t)strlen(needle);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes text = draw->kind == jui_draw_text ? jui_frame_words(&engine.frame, draw) : (JuiBytes){0, 0};
        if (text.length == length && memcmp(text.bytes, needle, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool draw_inside(const JuiA11yRow *cell, uint32_t kind) {
    uint32_t left = sdk_left(cell->point);
    uint32_t top = sdk_top(cell->point);
    uint32_t right = left + sdk_width(cell->size);
    uint32_t bottom = top + sdk_height(cell->size);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        SdkPoint where = kind == jui_draw_stroke && draw->text_offset < engine.frame.point_count
                             ? sdk_point(sdk_left(engine.frame.points[draw->text_offset]) / 4, sdk_top(engine.frame.points[draw->text_offset]) / 4)
                             : draw->point;
        uint32_t pos_x = sdk_left(where);
        uint32_t pos_y = sdk_top(where);
        if (draw->kind == kind && pos_x >= left && pos_x < right && pos_y >= top && pos_y < bottom) {
            return true;
        }
    }
    return false;
}

static void check_row_text(ctest_t *test, uint32_t row, uint32_t column, const char *expected) {
    const JuiA11yRow *cell = cell_at(row, column);
    CHECK(test, cell != 0);
    if (cell != 0) {
        JuiBytes name = row_name(cell);
        CHECK_EQ_MEM(test, name.bytes, name.length, expected, (uint32_t)strlen(expected));
    }
}

static void check_a11y_entry(ctest_t *test, uint32_t index, uint32_t role, const char *expected) {
    CHECK(test, index < engine.frame.a11y_count);
    if (index < engine.frame.a11y_count) {
        const JuiA11y *item = &engine.frame.a11y[index];
        JuiBytes name = jui_frame_name(&engine, item->node, item->text_offset, item->text_length);
        CHECK_EQ_U64(test, item->role, role);
        if (expected != 0) {
            CHECK_EQ_MEM(test, name.bytes, name.length, expected, (uint32_t)strlen(expected));
        }
    }
}

static void check_wide_heights(ctest_t *test) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell) {
            height = height == 0 ? sdk_height(entry->size) : height;
            CHECK_EQ_U64(test, sdk_height(entry->size), height);
        }
    }
    CHECK(test, height > 0);
}

static void a11y_names_and_order(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", "2027-01-09");
    add_entry(1, (EntrySpec){"2027-01-09", "Doors 21:00", "12:00", "Needs a yes", "warning", false, true});
    add_entry(2, (EntrySpec){"2027-01-09", "Northern Lights", "22:00", "Night", 0, true, true});
    add_entry(3, (EntrySpec){"2027-01-09", "Line-up", "18:00", "Needs a yes", "warning", false, false});
    add_entry(4, (EntrySpec){"2027-01-09", "Story", "20:00", "Planned", 0, false, false});
    add_entry(5, (EntrySpec){"2027-01-09", "Recap", "21:00", "Draft", 0, false, false});
    add_entry(6, (EntrySpec){"2027-01-11", "Weekly round-up", "20:00", "Planned", 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    check_row_text(test, 2, 6, "Saturday 9 January, today, Northern Lights, 2 Needs a yes, 2 more");
    check_row_text(test, 3, 1, "Monday 11 January, 1 more");
    CHECK_EQ_U64(test, engine.frame.a11y_count, 7);
    check_a11y_entry(test, 1, sdk_role_button, "22:00, Northern Lights, Night");
    check_a11y_entry(test, 2, sdk_role_button, 0);
    check_a11y_entry(test, 3, sdk_role_text, 0);
}

static void main_first_two_main_and_plus_n(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    add_entry(1, (EntrySpec){"2027-01-09", "Broken", "10:00", 0, "error", false, false});
    add_entry(2, (EntrySpec){"2027-01-09", "First Main", "22:00", "Night", 0, true, false});
    add_entry(3, (EntrySpec){"2027-01-09", "Second Main", "23:00", "Late", 0, true, false});
    add_entry(4, (EntrySpec){"2027-01-09", "Warn", "12:00", 0, "warning", false, false});
    add_entry(5, (EntrySpec){"2027-01-09", "Other", "14:00", "Ok", 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, draw_contains("+3"));
    const JuiA11yRow *day9 = cell_at(2, 6);
    CHECK(test, day9 != 0 && draw_inside(day9, jui_draw_stroke) && draw_inside(day9, jui_draw_icon));
    check_row_text(test, 2, 6, "Saturday 9 January, First Main, 1 trouble, 1 needs you, 2 more");
    CHECK_EQ_U64(test, engine.frame.a11y_count, 6);
}

static void today_marks_only_in_shown_month(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", "2027-01-08");
    add_entry(1, (EntrySpec){"2027-01-09", "Night", "22:00", 0, 0, true, false});
    attach_children();
    jui_engine_frame(&engine);
    check_row_text(test, 2, 5, "Friday 8 January, today");
    CHECK(test, cell_at(2, 5) != 0 && draw_inside(cell_at(2, 5), jui_draw_stroke));
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", "2027-02-08");
    add_entry(1, (EntrySpec){"2027-01-09", "Night", "22:00", 0, 0, true, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, cell_at(2, 5) != 0 && !draw_inside(cell_at(2, 5), jui_draw_stroke));
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, cell_at(2, 5) != 0 && !draw_inside(cell_at(2, 5), jui_draw_stroke));
}

static void counts_when_three_signs_do_not_fit(ctest_t *test) {
    start_calendar(320, 200);
    setup_root("2027-01-09", "2027-01", "2027-01-08");
    add_entry(1, (EntrySpec){"2027-01-09", "One", 0, 0, 0, true, false});
    add_entry(2, (EntrySpec){"2027-01-09", "Two", 0, 0, "warning", false, false});
    add_entry(3, (EntrySpec){"2027-01-09", "Three", 0, 0, "warning", false, false});
    add_entry(4, (EntrySpec){"2027-01-09", "Four", 0, 0, 0, false, false});
    add_entry(5, (EntrySpec){"2027-01-09", "Five", 0, 0, 0, false, false});
    add_entry(6, (EntrySpec){"2027-01-11", "Plain", 0, 0, 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, draw_contains("5!") && draw_contains("1") && !draw_contains("+3"));
    CHECK_EQ_U64(test, engine.frame.a11y_count, 7);
}

static uint32_t save_cells(CellBox *out) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count && count < cell_cap; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell) {
            out[count++] = (CellBox){entry->row, entry->column, entry->point, entry->size};
        }
    }
    return count;
}

static void tap_keeps_cells_and_updates_list(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    prop_text(slot_cal_empty, "Nothing here");
    add_entry(1, (EntrySpec){"2027-01-09", "Night", "22:00", "Night", 0, true, true});
    add_entry(2, (EntrySpec){"2027-01-11", "Post", "10:00", "Draft", 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    uint32_t count = save_cells(saved_cells);
    const JuiA11yRow *day10 = cell_at(2, 7);
    CHECK(test, day10 != 0);
    if (day10 != 0) { tap_point(sdk_left(day10->point) + sdk_width(day10->size) / 2, sdk_top(day10->point) + sdk_height(day10->size) / 2); }
    CHECK(test, draw_contains("Nothing here"));
    CHECK_EQ_U64(test, engine.action_count, 1);
    for (uint32_t i = 0; i < count; i++) {
        const JuiA11yRow *after = cell_at(saved_cells[i].row, saved_cells[i].column);
        CHECK(test, after != 0 && after->point == saved_cells[i].point && after->size == saved_cells[i].size);
    }
}

static void entry_action_only_and_non_action_not_target(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    add_entry(1, (EntrySpec){"2027-01-09", "Acts", "10:00", "Go", 0, true, true});
    add_entry(2, (EntrySpec){"2027-01-09", "Quiet", "11:00", "Read", 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 2);
    jui_engine_outbox_clear(&engine);
    const JuiTarget *target = engine.frame.target_count >= 2 ? &engine.frame.targets[1] : 0;
    CHECK(test, target != 0);
    if (target != 0) {
        tap_point(sdk_left(target->rect.point) + sdk_width(target->rect.size) / 2, sdk_top(target->rect.point) + sdk_height(target->rect.size) / 2);
    }
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, has_bytes(jui_engine_outbox(&engine), "e01"));
}

static void wide_narrow_bound_and_more(ctest_t *test) {
    start_calendar(800, 100);
    uint32_t bound = sdk_token(sdk_token_font_size_body) * wide_factor * wide_columns;
    set_viewport(bound - 1, 900, 100);
    setup_root("2027-01-09", "2027-01", 0);
    add_entry(1, (EntrySpec){"2027-01-09", "One", 0, 0, 0, true, false});
    add_entry(2, (EntrySpec){"2027-01-09", "Two", 0, 0, "warning", false, false});
    add_entry(3, (EntrySpec){"2027-01-09", "Three", 0, 0, 0, false, false});
    add_entry(4, (EntrySpec){"2027-01-09", "Four", 0, 0, 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, draw_contains("+2") && !draw_contains("2 more"));
    set_viewport(bound, 900, 100);
    jui_engine_frame(&engine);
    CHECK(test, draw_contains("2 more") && !draw_contains("+2"));
    CHECK_EQ_U64(test, engine.frame.a11y_count, 3);
    check_wide_heights(test);
}

static void invalid_day_and_sixty_entries(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-01", "2027-01", 0);
    add_entry(1, (EntrySpec){"bad-date", "Nope", 0, 0, 0, false, false});
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, jui_component_noted(&engine.tables, jui_component_row(&engine.tables, 0), jui_note_unshown_told));
    CHECK(test, jui_component_noted(&engine.tables, jui_component_row(&engine.tables, 1), jui_note_unshown));
    start_calendar(390, 100);
    setup_root("2027-01-01", "2027-01", 0);
    for (uint32_t i = 0; i < test_entries; i++) {
        uint32_t number = i % test_days + 1;
        char day[12] = {'2', '0', '2', '7', '-', '0', '1', '-', (char)('0' + number / decimal_base), (char)('0' + number % decimal_base), 0};
        add_entry(i + 1, (EntrySpec){day, "Item", "10:00", "Ok", 0, i < test_days, false});
    }
    attach_children();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_count, test_entries + 1);
}

static void without_children_and_day_change_refreshes(ctest_t *test) {
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    jui_engine_frame(&engine);
    check_row_text(test, 2, 6, "2027-01-09");
    start_calendar(390, 100);
    setup_root("2027-01-09", "2027-01", 0);
    data_text("/entry_day", "2027-01-09");
    add_component(1, entry_type, "e01");
    prop_bind(slot_day, "/entry_day");
    prop_text(slot_text, "Moved");
    child_ids[child_count++] = 1;
    attach_children();
    jui_engine_frame(&engine);
    CHECK(test, has_bytes(row_name(cell_at(2, 6)), "1 more"));
    data_text("/entry_day", "2027-01-12");
    jui_engine_frame(&engine);
    CHECK(test, !has_bytes(row_name(cell_at(2, 6)), "1 more") && has_bytes(row_name(cell_at(3, 2)), "1 more"));
}

CTEST_SUITE("entries",
            { "a11y_names_and_order", a11y_names_and_order },
            { "main_first_two_main_and_plus_n", main_first_two_main_and_plus_n },
            { "today_marks_only_in_shown_month", today_marks_only_in_shown_month },
            { "counts_when_three_signs_do_not_fit", counts_when_three_signs_do_not_fit },
            { "tap_keeps_cells_and_updates_list", tap_keeps_cells_and_updates_list },
            { "entry_action_only_and_non_action_not_target", entry_action_only_and_non_action_not_target },
            { "wide_narrow_bound_and_more", wide_narrow_bound_and_more },
            { "invalid_day_and_sixty_entries", invalid_day_and_sixty_entries },
            { "without_children_and_day_change_refreshes", without_children_and_day_change_refreshes })

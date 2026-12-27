#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    when_kind = 9,
    slot_label = 0,
    slot_value = 1,
    slot_time = 2,
    slot_min = 3,
    slot_max = 4,
    slot_step = 5,
    slot_placeholder = 8,
    slot_open = 9,
    slot_disabled = 10,
    slot_action = 11,
    buffer_bytes = 512,
    program_bytes = 128,
    wide_width = 720,
    wide_height = 600
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void open_writer(RecordsWriter *writer) {
    records_writer_open(writer, buffer, buffer_bytes, ++sequence);
}

static void open_surface(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    open_writer(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
}

static void start_surface(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    sequence = 0;
    jui_engine_init(&engine);
    open_writer(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
    open_surface(width, height);
}

static void start_when(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    start_surface(width, height);
    open_writer(&writer);
    RecordsComponent *node = records_writer_start(&writer, records_kind_component, 0);
    node->catalog = form_slot;
    node->type = when_kind;
    node->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
}

static void prop_text(uint32_t key, const char *text) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void prop_bool(uint32_t key, bool value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    apply(&writer);
}

static void prop_num(uint32_t key, int32_t value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_number;
    record->number = value;
    apply(&writer);
}

static void prop_program(uint32_t key, uint32_t flags, const uint8_t *code, uint32_t length) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->flags |= flags;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, code, length);
    apply(&writer);
}

static void prop_path(uint32_t key, const char *path) {
    uint8_t code[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    prop_program(key, 0, code, records_program_finish(&program_writer, code, program_bytes));
}

static void prop_action(const char *name) {
    uint8_t code[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program_writer, records_op_string, (const uint8_t *)name, (uint32_t)strlen(name));
    records_program_emit(&program_writer, records_op_object, 1, 0);
    prop_program(slot_action, records_property_event, code, records_program_finish(&program_writer, code, program_bytes));
}

static void set_data_text(const char *path, const char *text) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->value = records_value_string;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void set_data_bool(const char *path, bool value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static bool text_is(uint32_t offset, uint32_t length, const char *wanted) {
    JuiBytes got = jui_frame_text(&engine.frame, offset, length);
    size_t want_len = strlen(wanted);
    return got.length == want_len && memcmp(got.bytes, wanted, want_len) == 0;
}

static bool data_is(const char *path, const char *wanted) {
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), jui_bytes_of(path));
    JuiBytes got = jui_data_text(&engine.data, node);
    size_t want_len = strlen(wanted);
    return got.length == want_len && memcmp(got.bytes, wanted, want_len) == 0;
}

static bool data_flag(const char *path) {
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), jui_bytes_of(path));
    return jui_data_kind(&engine.data, node) == jui_kind_bool && jui_data_flag(&engine.data, node);
}

static void press_key(uint32_t key, uint32_t modifiers) {
    engine.input_modifiers = modifiers;
    jui_frame_enter(&engine);
    (void)form_package()->components[when_kind].event(0, sdk_event_key, key);
    engine.input_modifiers = 0;
    jui_engine_frame(&engine);
}

static void type_word(const char *word) {
    for (size_t i = 0; word[i] != 0; i++) {
        jui_frame_enter(&engine);
        (void)form_package()->components[when_kind].event(0, sdk_event_text, (uint8_t)word[i]);
    }
    jui_engine_frame(&engine);
}

static const JuiA11yRow *find_row_text(const char *wanted) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *row = &engine.frame.a11y_rows.rows[i];
        if (text_is(row->text_offset, row->text_length, wanted)) {
            return row;
        }
    }
    return 0;
}

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = phase;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    apply(&writer);
    jui_engine_frame(&engine);
}

static bool click_row(const char *text) {
    const JuiA11yRow *row = find_row_text(text);
    if (row == 0) {
        return false;
    }
    uint32_t left = sdk_left(row->point) + sdk_width(row->size) / 2;
    uint32_t top = sdk_top(row->point) + sdk_height(row->size) / 2;
    send_pointer(records_pointer_down, left, top);
    send_pointer(records_pointer_up, left, top);
    return true;
}

static bool has_drawn_text(const char *wanted) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && text_is(draw->text_offset, draw->text_length, wanted)) {
            return true;
        }
    }
    return false;
}

static uint32_t count_kind(uint32_t draw_kind, uint32_t box_kind) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        bool match = draw->kind == draw_kind && (draw_kind != jui_draw_rect || (draw->style & 255) == box_kind);
        total += match ? 1 : 0;
    }
    return total;
}

static void setup_bound(const char *initial, bool with_time, bool open) {
    start_when(wide_width, wide_height);
    prop_text(slot_label, "Publish");
    prop_path(slot_value, "/when");
    prop_path(slot_open, "/open");
    prop_bool(slot_time, with_time);
    prop_action("picked");
    set_data_text("/when", initial);
    set_data_bool("/open", open);
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
}

static void closed_shows_words_and_placeholder(ctest_t *test) {
    setup_bound("2027-01-09T20:00", true, false);
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_combobox);
    CHECK(test, text_is(engine.frame.a11y[0].value_offset, engine.frame.a11y[0].value_length, "Sat 9 Jan 2027, 20:00"));
    CHECK(test, has_drawn_text("Sat 9 Jan 2027, 20:00"));
    CHECK_EQ_U64(test, count_kind(jui_draw_rect, sdk_box_field), 1);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 0);
}

static void closed_empty_costs_one_box_and_one_text(ctest_t *test) {
    setup_bound("", true, false);
    prop_text(slot_label, "");
    prop_text(slot_placeholder, "Choose moment");
    jui_engine_frame(&engine);
    CHECK(test, has_drawn_text("Choose moment"));
    CHECK_EQ_U64(test, count_kind(jui_draw_rect, sdk_box_field), 1);
    CHECK_EQ_U64(test, count_kind(jui_draw_text, 0), 1);
}

static void a_day_keeps_the_time(ctest_t *test) {
    setup_bound("2027-01-09T20:00", true, true);
    CHECK(test, click_row("2027-01-12"));
    CHECK(test, data_is("/when", "2027-01-12T20:00"));
    CHECK(test, data_flag("/open"));
    CHECK_EQ_U64(test, engine.action_count, 1);
}

static void first_time_for_an_empty_value(ctest_t *test) {
    setup_bound("", true, true);
    prop_text(slot_min, "2027-01-09");
    jui_engine_frame(&engine);
    CHECK(test, click_row("2027-01-09"));
    CHECK(test, data_is("/when", "2027-01-09T09:00"));
    CHECK(test, data_flag("/open"));
    setup_bound("", true, true);
    prop_text(slot_min, "2027-01-09T09:05");
    prop_num(slot_step, 15);
    jui_engine_frame(&engine);
    CHECK(test, click_row("2027-01-09"));
    CHECK(test, data_is("/when", "2027-01-09T09:15"));
}

static void value_20_07_stands_in_list_and_keeps_minutes(ctest_t *test) {
    setup_bound("2027-01-09T20:07", true, true);
    prop_num(slot_step, 15);
    jui_engine_frame(&engine);
    const JuiA11yRow *before = find_row_text("20:00");
    const JuiA11yRow *exact = find_row_text("20:07");
    const JuiA11yRow *after = find_row_text("20:15");
    CHECK(test, before != 0 && exact != 0 && after != 0);
    if (before != 0 && exact != 0 && after != 0) {
        CHECK_EQ_U64(test, exact->down[0], before->down[0] + 1);
        CHECK_EQ_U64(test, after->down[0], exact->down[0] + 1);
        CHECK_EQ_U64(test, exact->down[1], 97);
        CHECK(test, (exact->flags & sdk_a11y_selected) != 0);
    }
    CHECK(test, click_row("2027-01-10"));
    CHECK(test, data_is("/when", "2027-01-10T20:07"));
}

static bool row_disabled(const char *text, bool expected) {
    const JuiA11yRow *row = find_row_text(text);
    return row != 0 && ((row->flags & sdk_a11y_disabled) != 0) == expected;
}

static void min_time_leaves_17_45_off_and_18_00_on(ctest_t *test) {
    setup_bound("2027-01-09T18:00", true, true);
    prop_text(slot_min, "2027-01-09T18:00");
    prop_num(slot_step, 15);
    jui_engine_frame(&engine);
    CHECK(test, row_disabled("2027-01-08", true));
    CHECK(test, row_disabled("2027-01-09", false));
    CHECK(test, row_disabled("17:45", true));
    CHECK(test, row_disabled("18:00", false));
    CHECK(test, click_row("17:45"));
    CHECK(test, data_is("/when", "2027-01-09T18:00"));
    CHECK_EQ_U64(test, engine.action_count, 0);
}

static void home_and_end_pick_allowed_time_bounds(ctest_t *test) {
    setup_bound("2027-01-09T11:30", true, true);
    prop_text(slot_min, "2027-01-09T09:00");
    prop_text(slot_max, "2027-01-09T12:00");
    prop_num(slot_step, 15);
    jui_engine_frame(&engine);
    const JuiA11yRow *first_off = find_row_text("12:15");
    CHECK(test, first_off != 0 && (first_off->flags & sdk_a11y_disabled) != 0);
    press_key(sdk_key_tab, 0);
    press_key(sdk_key_end, 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, data_is("/when", "2027-01-09T12:00"));
    CHECK(test, !data_flag("/open"));
    press_key(sdk_key_enter, 0);
    press_key(sdk_key_tab, 0);
    press_key(sdk_key_home, 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, data_is("/when", "2027-01-09T09:00"));
}

static void leap_day_and_year_change(ctest_t *test) {
    setup_bound("2028-02-29T10:30", true, false);
    CHECK(test, has_drawn_text("Tue 29 Feb 2028, 10:30"));
    press_key(sdk_key_up, 0);
    CHECK(test, data_is("/when", "2028-03-01T10:30"));
    setup_bound("2026-12-15T08:00", true, false);
    for (uint32_t i = 0; i < 31; i++) {
        press_key(sdk_key_up, 0);
    }
    CHECK(test, data_is("/when", "2027-01-15T08:00"));
}

static void invalid_value_shown_and_never_overwritten(ctest_t *test) {
    setup_bound("not-a-moment", true, false);
    CHECK(test, has_drawn_text("not-a-moment"));
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_invalid) != 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, data_flag("/open"));
    press_key(sdk_key_right, 0);
    press_key(sdk_key_escape, 0);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is("/when", "not-a-moment"));
    CHECK_EQ_U64(test, engine.action_count, 0);
    set_data_text("/when", "2027-02-29T10:00");
    jui_engine_frame(&engine);
    CHECK(test, has_drawn_text("2027-02-29T10:00"));
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_invalid) != 0);
}

static void escape_changes_nothing_and_one_action_per_choice(ctest_t *test) {
    setup_bound("2027-01-09T20:00", true, false);
    press_key(sdk_key_down, sdk_modifier_alt);
    CHECK(test, data_flag("/open"));
    press_key(sdk_key_right, 0);
    press_key(sdk_key_tab, 0);
    press_key(sdk_key_down, 0);
    press_key(sdk_key_escape, 0);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is("/when", "2027-01-09T20:00"));
    CHECK_EQ_U64(test, engine.action_count, 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, click_row("2027-01-11"));
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, data_flag("/open"));
    CHECK(test, click_row("20:15"));
    CHECK_EQ_U64(test, engine.action_count, 2);
    CHECK(test, !data_flag("/open"));
}

static void time_false_ignores_ten_letters_and_closes_on_day(ctest_t *test) {
    setup_bound("2027-01-09", false, false);
    CHECK(test, has_drawn_text("Sat 9 Jan 2027"));
    type_word("abcdefghij");
    CHECK(test, data_is("/when", "2027-01-09"));
    CHECK_EQ_U64(test, engine.action_count, 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, click_row("2027-01-12"));
    CHECK(test, data_is("/when", "2027-01-12"));
    CHECK(test, !data_flag("/open"));
    CHECK_EQ_U64(test, engine.action_count, 1);
}

static void today_marks_only_when_set(ctest_t *test) {
    setup_bound("2027-01-09T20:00", true, true);
    uint32_t plain_bars = count_kind(jui_draw_rect, sdk_box_button_primary);
    prop_text(6, "2027-01-08");
    jui_engine_frame(&engine);
    uint32_t with_today = count_kind(jui_draw_rect, sdk_box_button_primary);
    CHECK_EQ_U64(test, with_today, plain_bars + 1);
    CHECK(test, find_row_text("Times") != 0);
}

static void server_value_change_moves_mark_and_month(ctest_t *test) {
    setup_bound("2027-01-09T20:00", true, true);
    press_key(sdk_key_page_down, 0);
    CHECK(test, has_drawn_text("Feb 2027"));
    set_data_text("/when", "2027-04-15T14:30");
    jui_engine_frame(&engine);
    CHECK(test, has_drawn_text("Apr 2027"));
    const JuiA11yRow *day = find_row_text("2027-04-15");
    const JuiA11yRow *hour = find_row_text("14:30");
    CHECK(test, day != 0 && (day->flags & sdk_a11y_selected) != 0);
    CHECK(test, hour != 0 && (hour->flags & sdk_a11y_selected) != 0);
}

static void send_key(uint32_t named) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + named;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void click_field(void) {
    send_pointer(records_pointer_down, 100, 40);
    send_pointer(records_pointer_up, 100, 40);
}

static void check_open_close_preserves(ctest_t *test, const char *initial) {
    setup_bound(initial, true, false);
    prop_num(slot_step, 15);
    jui_engine_frame(&engine);
    click_field();
    CHECK(test, data_flag("/open"));
    click_field();
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is("/when", initial));
    CHECK_EQ_U64(test, engine.action_count, 0);
    click_field();
    CHECK(test, data_flag("/open"));
    press_key(sdk_key_right, 0);
    press_key(sdk_key_page_down, 0);
    send_key(records_named_escape);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is("/when", initial));
    CHECK_EQ_U64(test, engine.action_count, 0);
    click_field();
    CHECK(test, data_flag("/open"));
    jui_frame_enter(&engine);
    (void)form_package()->components[when_kind].event(0, sdk_event_dismiss, 0);
    jui_engine_frame(&engine);
    CHECK(test, !data_flag("/open"));
    CHECK(test, data_is("/when", initial));
    CHECK_EQ_U64(test, engine.action_count, 0);
}

static void open_close_without_choosing_preserves_value(ctest_t *test) {
    check_open_close_preserves(test, "2027-01-09T20:00");
    check_open_close_preserves(test, "2027-01-09T20:07");
    check_open_close_preserves(test, "not-a-date");
}

static void disabled_refuses_input_and_no_clock_used(ctest_t *test) {
    setup_bound("2027-01-09T11:30", true, false);
    prop_bool(slot_disabled, true);
    jui_engine_frame(&engine);
    CHECK(test, (engine.frame.a11y[0].flags & sdk_a11y_disabled) != 0);
    press_key(sdk_key_enter, 0);
    CHECK(test, !data_flag("/open"));
    setup_bound("", true, true);
    engine.wall = 1893456000000ULL;
    prop_text(slot_min, "2027-05-03");
    jui_engine_frame(&engine);
    CHECK(test, has_drawn_text("May 2027"));
}

CTEST_SUITE("when",
            { "closed_shows_words_and_placeholder", closed_shows_words_and_placeholder },
            { "closed_empty_costs_one_box_and_one_text", closed_empty_costs_one_box_and_one_text },
            { "a_day_keeps_the_time", a_day_keeps_the_time },
            { "first_time_for_an_empty_value", first_time_for_an_empty_value },
            { "value_20_07_stands_in_list_and_keeps_minutes", value_20_07_stands_in_list_and_keeps_minutes },
            { "min_time_leaves_17_45_off_and_18_00_on", min_time_leaves_17_45_off_and_18_00_on },
            { "home_and_end_pick_allowed_time_bounds", home_and_end_pick_allowed_time_bounds },
            { "leap_day_and_year_change", leap_day_and_year_change },
            { "invalid_value_shown_and_never_overwritten", invalid_value_shown_and_never_overwritten },
            { "escape_changes_nothing_and_one_action_per_choice", escape_changes_nothing_and_one_action_per_choice },
            { "time_false_ignores_ten_letters_and_closes_on_day", time_false_ignores_ten_letters_and_closes_on_day },
            { "server_value_change_moves_mark_and_month", server_value_change_moves_mark_and_month },
            { "open_close_without_choosing_preserves_value", open_close_without_choosing_preserves_value },
            { "disabled_refuses_input_and_no_clock_used", disabled_refuses_input_and_no_clock_used },
            { "today_marks_only_when_set", today_marks_only_when_set })

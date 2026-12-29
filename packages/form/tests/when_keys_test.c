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
    slot_open = 9,
    buffer_bytes = 512,
    program_bytes = 128,
    wide_width = 720,
    wide_height = 600,
    narrow_width = 360,
    narrow_height = 640
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t current_component;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void open_writer(RecordsWriter *writer) {
    records_writer_open(writer, buffer, buffer_bytes, ++sequence);
}

static void add_catalog(uint32_t slot, uint32_t hash, const char *identifier) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = slot;
    catalog->catalog_hash = hash;
    catalog->catalog_id = records_writer_tail(&writer, identifier, (uint32_t)strlen(identifier));
    apply(&writer);
}

static void start_surface(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    sequence = 0;
    current_component = 0;
    jui_engine_init(&engine);
    add_catalog(form_slot, form_package()->catalog_hash, form_id);
    (void)jui_engine_register(&engine, form_package());
    open_writer(&writer);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    open_writer(&writer);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsComponent *node = records_writer_start(&writer, records_kind_component, 0);
    node->component = slot;
    node->catalog = 0;
    node->type_name = records_writer_tail(&writer, type, (uint32_t)strlen(type));
    node->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
    current_component = slot;
}

static void add_component(uint32_t slot, uint32_t catalog, uint32_t type, const char *name) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsComponent *node = records_writer_start(&writer, records_kind_component, 0);
    node->component = slot;
    node->catalog = catalog;
    node->type = type;
    node->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
    current_component = slot;
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply(&writer);
}

static void prop_text(uint32_t key, const char *text) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}

static void prop_bool(uint32_t key, bool value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    apply(&writer);
}

static void prop_num(uint32_t key, int32_t value) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_number;
    record->number = value;
    apply(&writer);
}

static void prop_path(uint32_t key, const char *path) {
    uint8_t code[program_bytes];
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, code, program_bytes);
    RecordsWriter writer;
    open_writer(&writer);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->component = current_component;
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, code, length);
    apply(&writer);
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

static void send_code(uint32_t code) {
    RecordsWriter writer;
    open_writer(&writer);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void send_named(uint32_t named) {
    send_code(records_key_named_base + named);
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

static const JuiA11yRow *find_row_text(const char *wanted) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *row = &engine.frame.a11y_rows.rows[i];
        if (text_is(row->text_offset, row->text_length, wanted)) {
            return row;
        }
    }
    return 0;
}

static bool is_active(const char *wanted) {
    const JuiA11yRow *row = find_row_text(wanted);
    return row != 0 && (row->flags & sdk_a11y_active) != 0;
}

static void setup_single(uint32_t width, uint32_t height, bool open) {
    start_surface(width, height);
    add_component(0, form_slot, when_kind, "root");
    prop_text(slot_label, "Start");
    prop_path(slot_value, "/when");
    prop_path(slot_open, "/open");
    prop_bool(slot_time, true);
    prop_num(slot_step, 15);
    set_data_text("/when", "2027-01-09T20:00");
    set_data_bool("/open", open);
    jui_engine_frame(&engine);
}

static void reopen_with_space(ctest_t *test) {
    send_named(records_named_enter);
    send_code(' ');
    CHECK(test, data_flag("/open"));
    CHECK(test, is_active("20:15"));
    send_named(records_named_enter);
    CHECK(test, !data_flag("/open"));
}

static void pick_time_by_keys(ctest_t *test) {
    send_named(records_named_arrow_down);
    CHECK(test, is_active("20:15"));
    send_named(records_named_enter);
    CHECK(test, data_is("/when", "2027-01-10T20:15") && !data_flag("/open"));
    CHECK_EQ_U64(test, engine.focus.row, 0);
}

static void field_day_time_closed(ctest_t *test) {
    setup_single(wide_width, wide_height, false);
    send_named(records_named_tab);
    CHECK_EQ_U64(test, engine.focus.row, 0);
    send_named(records_named_enter);
    CHECK(test, data_flag("/open") && is_active("2027-01-09") && !is_active("20:00"));
    send_named(records_named_arrow_right);
    CHECK(test, is_active("2027-01-10"));
    send_named(records_named_enter);
    CHECK(test, data_is("/when", "2027-01-10T20:00") && data_flag("/open") && is_active("20:00"));
    pick_time_by_keys(test);
    reopen_with_space(test);
}

static void back_to_month_and_escape(ctest_t *test) {
    setup_single(wide_width, wide_height, false);
    send_named(records_named_tab);
    send_named(records_named_enter);
    send_named(records_named_enter);
    CHECK(test, is_active("20:00"));
    send_named(records_named_arrow_down);
    CHECK(test, is_active("20:15"));
    send_named(records_named_arrow_left);
    CHECK(test, is_active("2027-01-09") && !is_active("20:15"));
    send_named(records_named_arrow_right);
    CHECK(test, is_active("2027-01-10"));
    send_named(records_named_escape);
    CHECK(test, !data_flag("/open") && data_is("/when", "2027-01-09T20:00"));
    CHECK_EQ_U64(test, engine.focus.row, 0);
}

static const JuiDraw *find_rect(uint32_t want_box, uint32_t min_left) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        bool match = draw->kind == jui_draw_rect && (draw->style & UINT8_MAX) == want_box;
        if (match && sdk_left(draw->point) >= min_left) {
            return draw;
        }
    }
    return 0;
}

static void check_pill_gaps(ctest_t *test, const JuiDraw *panel, const JuiDraw *divider, const JuiDraw *time_pill) {
    CHECK_EQ_U64(test, sdk_left(time_pill->point) - (sdk_left(divider->point) + sdk_width(divider->size)), 4);
    CHECK_EQ_U64(test, sdk_left(panel->point) + sdk_width(panel->size) - (sdk_left(time_pill->point) + sdk_width(time_pill->size)), 4);
}

static void wide_time_pill_inset(ctest_t *test) {
    setup_single(wide_width, wide_height, true);
    const JuiDraw *panel = find_rect(sdk_box_popup, 0);
    const JuiDraw *divider = find_rect(sdk_box_divider, 0);
    const JuiDraw *time_pill = divider != 0 ? find_rect(sdk_box_button_primary, sdk_left(divider->point) + 1) : 0;
    CHECK(test, panel != 0);
    CHECK(test, divider != 0);
    CHECK(test, time_pill != 0);
    if (panel != 0 && divider != 0 && time_pill != 0) {
        check_pill_gaps(test, panel, divider, time_pill);
    }
}

static void narrow_four_time_rows(ctest_t *test) {
    setup_single(narrow_width, narrow_height, true);
    uint32_t options = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        options += engine.frame.a11y_rows.rows[i].role == sdk_role_option ? 1 : 0;
    }
    CHECK_EQ_U64(test, options, 4);
    const JuiA11yRow *list = find_row_text("Times");
    const JuiA11yRow *day = find_row_text("2027-01-31");
    CHECK(test, list != 0 && day != 0 && sdk_top(list->point) > sdk_top(day->point) + sdk_height(day->size));
}

static void open_and_closed_announce_value_words(ctest_t *test) {
    setup_single(wide_width, wide_height, false);
    CHECK(test, text_is(engine.frame.a11y[0].value_offset, engine.frame.a11y[0].value_length, "Sat 9 Jan 2027, 20:00"));
    set_data_bool("/open", true);
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.a11y[0].role == sdk_role_combobox && (engine.frame.a11y[0].flags & sdk_a11y_expanded) != 0);
    CHECK(test, text_is(engine.frame.a11y[0].value_offset, engine.frame.a11y[0].value_length, "Sat 9 Jan 2027, 20:00"));
    CHECK(test, find_row_text("Sat 9 Jan 2027, 20:00") == 0);
    setup_single(narrow_width, narrow_height, true);
    CHECK(test, text_is(engine.frame.a11y[0].value_offset, engine.frame.a11y[0].value_length, "Sat 9 Jan 2027, 20:00"));
    CHECK(test, find_row_text("Sat 9 Jan 2027, 20:00") == 0);
}

static void tab_leaves_open_picker(ctest_t *test) {
    const uint32_t kids[2] = {1, 2};
    start_surface(wide_width, wide_height);
    add_basic(0, "root", "Column");
    set_children(0, kids, 2);
    add_component(1, form_slot, when_kind, "first");
    prop_text(slot_label, "First");
    prop_path(slot_value, "/when");
    prop_path(slot_open, "/open");
    add_component(2, form_slot, when_kind, "second");
    prop_text(slot_label, "Second");
    prop_path(slot_value, "/other");
    set_data_text("/when", "2027-01-09T20:00");
    set_data_bool("/open", false);
    jui_engine_frame(&engine);
    send_named(records_named_tab);
    uint32_t first_row = engine.focus.row;
    send_named(records_named_enter);
    CHECK(test, data_flag("/open"));
    send_named(records_named_tab);
    CHECK(test, engine.focus.row != first_row);
}

static bool active_in_list(const char *wanted) {
    const JuiA11yRow *list = find_row_text("Times");
    const JuiA11yRow *row = find_row_text(wanted);
    if (list == 0 || row == 0 || (row->flags & sdk_a11y_active) == 0) {
        return false;
    }
    return sdk_top(row->point) >= sdk_top(list->point) &&
           sdk_top(row->point) + sdk_height(row->size) <= sdk_top(list->point) + sdk_height(list->size);
}

static void setup_bounded(void) {
    start_surface(wide_width, wide_height);
    add_component(0, form_slot, when_kind, "root");
    prop_text(slot_label, "Start");
    prop_path(slot_value, "/when");
    prop_path(slot_open, "/open");
    prop_path(slot_min, "/min");
    prop_path(slot_max, "/max");
    prop_bool(slot_time, true);
    prop_num(slot_step, 60);
    set_data_text("/when", "2027-01-09T19:00");
    set_data_text("/min", "2027-01-09T18:00");
    set_data_text("/max", "2027-01-09T22:00");
    set_data_bool("/open", false);
    jui_engine_frame(&engine);
}

static void set_when_and_key(const char *when, uint32_t named) {
    set_data_text("/when", when);
    jui_engine_frame(&engine);
    send_named(named);
}

static void page_keys_bounded_and_out_of_range(ctest_t *test) {
    setup_bounded();
    send_named(records_named_tab);
    send_named(records_named_enter);
    send_named(records_named_enter);
    CHECK(test, is_active("19:00"));
    send_named(records_named_page_down);
    CHECK(test, is_active("22:00"));
    send_named(records_named_page_up);
    CHECK(test, is_active("18:00"));
    set_when_and_key("2027-01-09T09:00", records_named_arrow_down);
    CHECK(test, is_active("19:00"));
    set_when_and_key("2027-01-09T10:00", records_named_page_down);
    CHECK(test, is_active("22:00"));
    set_when_and_key("2027-01-09T11:00", records_named_arrow_up);
    CHECK(test, is_active("18:00"));
    set_when_and_key("2027-01-09T23:00", records_named_arrow_up);
    CHECK(test, is_active("21:00"));
    set_data_text("/max", "2027-01-09T20:00");
    jui_engine_frame(&engine);
    send_named(records_named_arrow_up);
    CHECK(test, is_active("19:00"));
}

static void page_keys_phone_sheet_keeps_active_visible(ctest_t *test) {
    setup_single(390, 700, false);
    send_named(records_named_tab);
    send_named(records_named_enter);
    send_named(records_named_enter);
    CHECK(test, active_in_list("20:00"));
    send_named(records_named_page_down);
    CHECK(test, active_in_list("21:15"));
    send_named(records_named_page_up);
    CHECK(test, active_in_list("20:00"));
    send_named(records_named_end);
    CHECK(test, active_in_list("23:45"));
    send_named(records_named_home);
    CHECK(test, active_in_list("00:00"));
    send_named(records_named_page_down);
    CHECK(test, active_in_list("01:15"));
    send_named(records_named_enter);
    CHECK(test, data_is("/when", "2027-01-09T01:15") && !data_flag("/open"));
}

CTEST_SUITE("when_keys",
            { "field_day_time_closed", field_day_time_closed },
            { "back_to_month_and_escape", back_to_month_and_escape },
            { "wide_time_pill_inset", wide_time_pill_inset },
            { "narrow_four_time_rows", narrow_four_time_rows },
            { "open_and_closed_announce_value_words", open_and_closed_announce_value_words },
            { "tab_leaves_open_picker", tab_leaves_open_picker },
            { "page_keys_bounded_and_out_of_range", page_keys_bounded_and_out_of_range },
            { "page_keys_phone_sheet_keeps_active_visible", page_keys_phone_sheet_keeps_active_visible })

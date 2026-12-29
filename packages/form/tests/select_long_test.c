#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 128,
    slot_root = 0,
    slot_field = 1,
    slot_first = 2,
    slot_second = 3,
    slot_third = 4,
    slot_fourth = 5,
    kind_select = 0,
    kind_option = 1,
    kind_auto = 2,
    prop_label = 0,
    prop_value = 1,
    prop_mode = 2,
    prop_hint = 3,
    prop_open = 4,
    prop_auto_hint = 2,
    mode_multiple = 2,
    mark_bytes = 3,
    exact_bytes = 128
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static const char short_hint[] = "Pick";
static const char short_one[] = "Tea";
static const char short_two[] = "Water";
static const char long_hint[] = "Choose the town where the delivery goes to, or leave it empty";
static const char long_one[] = "Gin and tonic with a slice of lime and very much ice from the cellar";
static const char long_two[] = "Gin and tonic with a slice of lime and very much ice from the cellar and more";
static const uint8_t ellipsis_mark[mark_bytes] = {0xE2, 0x80, 0xA6};

static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void set_viewport(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply(&writer);
}

static void start_page(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    sequence = 0;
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
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    set_viewport(width, height);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = 0;
    component->type_name = records_writer_tail(&writer, type, (uint32_t)strlen(type));
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void add_form(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply(&writer);
}

static void set_text(uint32_t slot, uint32_t key, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    property->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void set_bound(uint32_t slot, uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void set_flag(uint32_t slot, uint32_t key, uint32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_boolean;
    property->number = value;
    apply(&writer);
}

static void set_num(uint32_t slot, uint32_t key, int32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_number;
    property->number = value;
    apply(&writer);
}

static void write_text(const char *path, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_string;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    write->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void write_array(const char *path, int32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_array;
    write->number = length;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static void write_array_str(const char *path, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_string;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    write->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

static const JuiDraw *draw_of_kind(uint32_t node, uint32_t kind) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == kind) {
            return draw;
        }
    }
    return 0;
}

static bool text_is(JuiBytes text, const char *want) {
    size_t length = strlen(want);
    return text.length == length && memcmp(text.bytes, want, length) == 0;
}

static bool ends_with_dots(JuiBytes text) {
    return text.length >= mark_bytes && memcmp(text.bytes + text.length - mark_bytes, ellipsis_mark, mark_bytes) == 0;
}

static bool text_before_arrow(uint32_t node) {
    const JuiDraw *text = draw_of_kind(node, jui_draw_text);
    const JuiDraw *arrow = draw_of_kind(node, jui_draw_icon);
    if (text == 0 || arrow == 0) {
        return false;
    }
    uint32_t padding = jui_host_token(sdk_token_control_padding);
    uint32_t text_right = sdk_left(text->point) + sdk_width(text->size);
    return text_right + padding <= sdk_left(arrow->point);
}

static bool option_fits_inside(uint32_t node) {
    const JuiDraw *text = draw_of_kind(node, jui_draw_text);
    if (text == 0) {
        return false;
    }
    uint32_t padding = jui_host_token(sdk_token_control_padding);
    uint32_t left = sdk_left(engine.frame.point[node]) + padding;
    uint32_t right = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) - padding;
    return sdk_left(text->point) >= left && sdk_left(text->point) + sdk_width(text->size) <= right;
}

static bool a11y_desc_is(uint32_t node, const char *want) {
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        if (engine.frame.descriptions[i].node == node) {
            JuiBytes text = jui_frame_text(&engine.frame, engine.frame.descriptions[i].offset, engine.frame.descriptions[i].length);
            return text_is(text, want);
        }
    }
    return false;
}

static bool a11y_name_is(uint32_t node, const char *want) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            JuiBytes text = jui_frame_name(&engine, node, engine.frame.a11y[i].text_offset, engine.frame.a11y[i].text_length);
            return text_is(text, want);
        }
    }
    return false;
}

static void restore_theme(void) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 100);
}

static void build_select_page(uint32_t width, uint32_t height, bool open) {
    uint32_t root_kids[] = {slot_field};
    uint32_t options[] = {slot_first, slot_second};
    start_page(width, height);
    add_basic(slot_root, "root", "Column");
    add_form(slot_field, "drink", kind_select);
    set_bound(slot_field, prop_hint, "/hint");
    set_bound(slot_field, prop_value, "/value");
    set_flag(slot_field, prop_open, open ? 1 : 0);
    add_form(slot_first, "one", kind_option);
    set_bound(slot_first, prop_label, "/one");
    set_text(slot_first, prop_value, "one");
    add_form(slot_second, "two", kind_option);
    set_bound(slot_second, prop_label, "/two");
    set_text(slot_second, prop_value, "two");
    write_array("/value", 0);
    write_text("/hint", short_hint);
    write_text("/one", short_one);
    write_text("/two", short_two);
    set_children(slot_root, root_kids, 1);
    set_children(slot_field, options, 2);
    jui_engine_frame(&engine);
}

static void check_option_cut(ctest_t *test, uint32_t slot, const char *want_name) {
    uint32_t node = node_of(slot);
    const JuiDraw *text = draw_of_kind(node, jui_draw_text);
    CHECK(test, text != 0);
    CHECK(test, ends_with_dots(jui_engine_draw_text(&engine, text)));
    CHECK(test, option_fits_inside(node));
    CHECK(test, a11y_name_is(node, want_name));
}

static void check_cut_hint_and_options(ctest_t *test, uint32_t field_node, bool open) {
    const JuiDraw *hint = draw_of_kind(field_node, jui_draw_text);
    CHECK(test, hint != 0);
    CHECK(test, ends_with_dots(jui_engine_draw_text(&engine, hint)));
    CHECK(test, text_before_arrow(field_node));
    CHECK(test, a11y_desc_is(field_node, long_hint));
    if (open) {
        check_option_cut(test, slot_first, long_one);
        check_option_cut(test, slot_second, long_two);
    }
}

static void updated_long_hint_and_options_cut_with_dots(ctest_t *test) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 100);
    build_select_page(360, 640, false);
    uint32_t field = node_of(slot_field);
    const JuiDraw *hint = draw_of_kind(field, jui_draw_text);
    CHECK(test, hint != 0 && text_is(jui_engine_draw_text(&engine, hint), short_hint));
    write_text("/hint", long_hint);
    write_text("/one", long_one);
    write_text("/two", long_two);
    jui_engine_frame(&engine);
    check_cut_hint_and_options(test, node_of(slot_field), false);
    set_flag(slot_field, prop_open, 1);
    jui_engine_frame(&engine);
    check_cut_hint_and_options(test, node_of(slot_field), true);
    restore_theme();
}

static void double_text_on_narrow_screen_keeps_hint_before_arrow(ctest_t *test) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 200);
    build_select_page(320, 640, false);
    write_text("/hint", long_hint);
    jui_engine_frame(&engine);
    uint32_t field = node_of(slot_field);
    const JuiDraw *hint = draw_of_kind(field, jui_draw_text);
    CHECK(test, hint != 0 && ends_with_dots(jui_engine_draw_text(&engine, hint)));
    CHECK(test, text_before_arrow(field));
    CHECK(test, a11y_desc_is(field, long_hint));
    restore_theme();
}

static uint32_t exact_fit_length(uint32_t limit, char *out) {
    uint32_t len = 0;
    while (len + 1 < exact_bytes) {
        out[len] = 'a';
        out[len + 1] = 0;
        uint32_t width = sdk_width(jui_host_text_size((JuiBytes){(const uint8_t *)out, len + 1}, sdk_style_placeholder, 0));
        if (width > limit) {
            out[len] = 0;
            return len;
        }
        len++;
    }
    return len;
}

static void check_hint_drawn(ctest_t *test, const char *word, bool cut) {
    uint32_t field = node_of(slot_field);
    const JuiDraw *hint = draw_of_kind(field, jui_draw_text);
    CHECK(test, hint != 0);
    JuiBytes drawn = jui_engine_draw_text(&engine, hint);
    CHECK(test, cut ? ends_with_dots(drawn) : text_is(drawn, word));
    CHECK(test, !cut ? !ends_with_dots(drawn) : text_before_arrow(field));
}

static void hint_that_fits_exactly_is_drawn_whole(ctest_t *test) {
    char word[exact_bytes];
    restore_theme();
    build_select_page(360, 640, false);
    uint32_t field = node_of(slot_field);
    const JuiDraw *arrow = draw_of_kind(field, jui_draw_icon);
    const JuiDraw *hint = draw_of_kind(field, jui_draw_text);
    CHECK(test, arrow != 0);
    CHECK(test, hint != 0);
    uint32_t padding = jui_host_token(sdk_token_control_padding);
    uint32_t room = sdk_left(arrow->point) - padding - sdk_left(hint->point);
    uint32_t len = exact_fit_length(room, word);
    CHECK(test, len > 0);
    write_text("/hint", word);
    jui_engine_frame(&engine);
    check_hint_drawn(test, word, false);
    word[len] = 'a';
    word[len + 1] = 0;
    write_text("/hint", word);
    jui_engine_frame(&engine);
    check_hint_drawn(test, word, true);
}

static const JuiDraw *drawn_text(uint32_t node, const char *want) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node && text_is(jui_engine_draw_text(&engine, draw), want)) {
            return draw;
        }
    }
    return 0;
}

static bool has_drawn_text(uint32_t node, const char *want) {
    return drawn_text(node, want) != 0;
}

static void add_option(uint32_t slot, const char *name, const char *label, const char *value) {
    add_form(slot, name, kind_option);
    set_text(slot, prop_label, label);
    set_text(slot, prop_value, value);
}

static void multiple_select_keeps_tags_and_plus_count(ctest_t *test) {
    uint32_t root_kids[] = {slot_field};
    uint32_t options[] = {slot_first, slot_second, slot_third, slot_fourth};
    restore_theme();
    start_page(280, 240);
    add_basic(slot_root, "root", "Column");
    add_form(slot_field, "extras", kind_select);
    set_num(slot_field, prop_mode, mode_multiple);
    set_bound(slot_field, prop_value, "/extras");
    set_text(slot_field, prop_hint, "None");
    add_option(slot_first, "oat", "Oat milk", "oat");
    add_option(slot_second, "ice", "Ice", "ice");
    add_option(slot_third, "sugar", "Brown sugar", "sugar");
    add_option(slot_fourth, "vanilla", "Vanilla syrup", "vanilla");
    write_array("/extras", 4);
    write_array_str("/extras/0", "oat");
    write_array_str("/extras/1", "ice");
    write_array_str("/extras/2", "sugar");
    write_array_str("/extras/3", "vanilla");
    set_children(slot_root, root_kids, 1);
    set_children(slot_field, options, 4);
    jui_engine_frame(&engine);
    uint32_t field = node_of(slot_field);
    CHECK(test, has_drawn_text(field, "Oat milk") && has_drawn_text(field, "Ice"));
    CHECK(test, has_drawn_text(field, "+2") && !has_drawn_text(field, "Brown sugar"));
}

static void autocomplete_option_cuts_with_dots(ctest_t *test) {
    uint32_t root_kids[] = {slot_field};
    uint32_t options[] = {slot_first};
    restore_theme();
    start_page(360, 640);
    add_basic(slot_root, "root", "Column");
    add_form(slot_field, "guest", kind_auto);
    set_bound(slot_field, prop_value, "/guest");
    set_text(slot_field, prop_auto_hint, "Name");
    add_form(slot_first, "one", kind_option);
    set_text(slot_first, prop_label, long_one);
    set_text(slot_first, prop_value, "one");
    write_text("/guest", "G");
    set_children(slot_root, root_kids, 1);
    set_children(slot_field, options, 1);
    jui_engine_frame(&engine);
    uint32_t field = node_of(slot_field);
    engine.focus.row = engine.frame.row[field];
    jui_engine_frame(&engine);
    uint32_t one = node_of(slot_first);
    const JuiDraw *text = draw_of_kind(one, jui_draw_text);
    CHECK(test, text != 0 && ends_with_dots(jui_engine_draw_text(&engine, text)) && option_fits_inside(one));
    CHECK(test, a11y_name_is(one, long_one));
}

static void double_text_keeps_plus_count_before_arrow(ctest_t *test) {
    uint32_t root_kids[] = {slot_field};
    uint32_t options[] = {slot_first, slot_second};
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 200);
    start_page(320, 640);
    add_basic(slot_root, "root", "Column");
    add_form(slot_field, "extras", kind_select);
    set_num(slot_field, prop_mode, mode_multiple);
    set_bound(slot_field, prop_value, "/extras");
    add_option(slot_first, "one", long_one, "one");
    add_option(slot_second, "two", "Ice", "two");
    write_array("/extras", 2);
    write_array_str("/extras/0", "one");
    write_array_str("/extras/1", "two");
    set_children(slot_root, root_kids, 1);
    set_children(slot_field, options, 2);
    jui_engine_frame(&engine);
    uint32_t field = node_of(slot_field);
    const JuiDraw *more = drawn_text(field, "+1");
    const JuiDraw *arrow = draw_of_kind(field, jui_draw_icon);
    CHECK(test, more != 0 && arrow != 0);
    CHECK(test, more != 0 && arrow != 0 && sdk_left(more->point) + sdk_width(more->size) <= sdk_left(arrow->point));
    restore_theme();
}

CTEST_SUITE("select_long",
            {"updated_long_hint_and_options_cut_with_dots", updated_long_hint_and_options_cut_with_dots},
            {"double_text_on_narrow_screen_keeps_hint_before_arrow", double_text_on_narrow_screen_keeps_hint_before_arrow},
            {"hint_that_fits_exactly_is_drawn_whole", hint_that_fits_exactly_is_drawn_whole},
            {"multiple_select_keeps_tags_and_plus_count", multiple_select_keeps_tags_and_plus_count},
            {"autocomplete_option_cuts_with_dots", autocomplete_option_cuts_with_dots},
            {"double_text_keeps_plus_count_before_arrow", double_text_keeps_plus_count_before_arrow})

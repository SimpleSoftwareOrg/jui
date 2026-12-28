#include <stdio.h>
#include <string.h>

#include "core/engine/walk.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme.h"

enum {
    slot_root,
    slot_list,
    slot_row,
    slot_index,
    slot_text,
    slot_act,
    slot_stack,
    slot_name,
    slot_day,
    slot_outer,
    slot_inner,
    slot_figure,
    slot_bar,
    slot_time,
    slot_dot,
    slot_mid,
    task_count = 3,
    narrow_width = 200
};

static JuiEngine engine;
static char path[32];
static char text[32];
static uint8_t record_buf[128];

typedef struct {
    bool rows;
    bool button;
    const char *stack;
    uint32_t lines;
} Entry;

static const Entry two_lines = {true, true, "Column", 2};
static const Entry one_line = {true, true, "Column", 1};

static void tasks_screen(uint32_t offset) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t top[] = {slot_list};
    uint32_t cells[] = {slot_index, slot_text};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, top, 1);
    kit_component(&engine, slot_list, "list", "List");
    kit_template(&engine, slot_list, slot_row, "/tasks");
    kit_component(&engine, slot_row, "row", "Row");
    kit_children(&engine, slot_row, cells, 2);
    kit_component(&engine, slot_index, "item_index", "Text");
    kit_index(&engine, slot_index, "text", offset);
    kit_component(&engine, slot_text, "item_text", "Text");
    kit_bound(&engine, slot_text, "text", "");
    const char *names[task_count] = {"Buy Milk", "Clean Kitchen", "Pay Bills"};
    for (uint32_t i = 0; i < task_count; i++) {
        snprintf(path, sizeof path, "/tasks/%u", i);
        kit_data_text(&engine, path, names[i]);
    }
    jui_engine_frame(&engine);
}

static uint32_t row_node(uint32_t slot, uint32_t item) {
    for (uint32_t node = 0; node < jui_walk_count(&engine); node++) {
        JuiWalkNode walked;
        if (jui_walk_node(&engine, node, &walked) && walked.component == slot && walked.item == item) {
            return node;
        }
    }
    return jui_row_none;
}

static const char *text_of(uint32_t slot, uint32_t item) {
    JuiWalkProperty property = {{(const uint8_t *)"text", 4}, 0};
    JuiValue value;
    text[0] = 0;
    uint32_t node = row_node(slot, item);
    if (node == jui_row_none || !jui_walk_value(&engine, node, &property, &value)) {
        return text;
    }
    if (value.type == jui_type_number) {
        snprintf(text, sizeof text, "%g", jui_number_to_double(value.number));
    } else if (value.type == jui_type_string && value.text.length < sizeof text) {
        memcpy(text, value.text.bytes, value.text.length);
        text[value.text.length] = 0;
    }
    return text;
}

static void each_item_has_its_own_index_and_text(ctest_t *test) {
    tasks_screen(0);
    CHECK_EQ_STR(test, text_of(slot_index, 0), "0");
    CHECK_EQ_STR(test, text_of(slot_index, 2), "2");
    CHECK_EQ_STR(test, text_of(slot_text, 0), "Buy Milk");
    CHECK_EQ_STR(test, text_of(slot_text, 1), "Clean Kitchen");
    CHECK_EQ_STR(test, text_of(slot_text, 2), "Pay Bills");
    CHECK_EQ_U64(test, row_node(slot_index, task_count), jui_row_none);
}

static void an_offset_counts_from_it(ctest_t *test) {
    tasks_screen(1);
    CHECK_EQ_STR(test, text_of(slot_index, 0), "1");
    CHECK_EQ_STR(test, text_of(slot_index, 2), "3");
}

static void apply_rows(uint32_t slot) {
    static const char key[] = "juiRows";
    RecordsWriter writer;
    records_writer_open(&writer, record_buf, sizeof record_buf, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->number = 1;
    record->key_name = records_writer_tail(&writer, key, sizeof key - 1);
    JuiBytes bytes = {record_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void add_words(uint32_t slot, const char *name, const char *words) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", words);
}

static void add_stack(Entry entry, const char *name) {
    static const uint32_t words[] = {slot_name, slot_day};
    kit_component(&engine, slot_stack, "stack", entry.stack);
    add_words(slot_name, "name", name);
    add_words(slot_day, "day", "Friday");
    kit_children(&engine, slot_stack, words, entry.lines);
}

static void entry_screen(Entry entry, const char *name) {
    static uint32_t top[1];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, narrow_width, 300);
    kit_component(&engine, slot_root, "root", "Column");
    if (entry.rows) {
        apply_rows(slot_root);
    }
    top[0] = entry.button ? slot_act : slot_stack;
    kit_children(&engine, slot_root, top, 1);
    if (entry.button) {
        kit_component(&engine, slot_act, "act", "Button");
        kit_text(&engine, slot_act, "variant", "borderless");
        kit_child_at(&engine, slot_act, "child", slot_stack);
    }
    add_stack(entry, name);
    jui_engine_frame(&engine);
}

static uint32_t height_of(uint32_t slot) {
    return sdk_height(engine.frame.size[kit_node_of(&engine, slot)]);
}

static uint32_t gap_of_lines(void) {
    uint32_t name = kit_node_of(&engine, slot_name);
    uint32_t day = kit_node_of(&engine, slot_day);
    return sdk_top(engine.frame.point[day]) - sdk_top(engine.frame.point[name]) - sdk_height(engine.frame.size[name]);
}

static void use_density(uint32_t density, uint32_t scale) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, records_motion_full, scale);
}

static uint32_t close_lines_height(void) {
    uint32_t around = jui_host_token(sdk_token_gap) * 2;
    uint32_t lines = height_of(slot_name) + jui_host_token(sdk_token_focus_width) + height_of(slot_day) + around;
    uint32_t least = jui_host_token(sdk_token_control_height);
    return lines > least ? lines : least;
}

static void two_lines_touch(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    entry_screen(two_lines, "Entry");
    CHECK_EQ_U64(test, jui_host_token(sdk_token_focus_width), 3);
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_focus_width));
    CHECK_EQ_U64(test, height_of(slot_act), close_lines_height());
}

static void a_wrapped_name_and_the_day_touch(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    entry_screen(two_lines, "A name too long for one line");
    CHECK(test, height_of(slot_name) > height_of(slot_day));
    CHECK_EQ_U64(test, height_of(slot_act), close_lines_height());
}

static void a_row_with_one_line_keeps_its_height(ctest_t *test) {
    static const uint32_t densities[] = {JUI_THEME_DENSITY_TOUCH, JUI_THEME_DENSITY_COMFORTABLE, JUI_THEME_DENSITY_COMPACT};
    static const uint32_t heights[] = {48, 38, 30};
    for (uint32_t i = 0; i < sizeof densities / sizeof densities[0]; i++) {
        use_density(densities[i], 100);
        entry_screen(one_line, "Entry");
        CHECK_EQ_U64(test, height_of(slot_act), heights[i]);
        CHECK(test, height_of(slot_act) >= jui_host_token(sdk_token_control_height));
        entry_screen(two_lines, "Entry");
        CHECK(test, height_of(slot_act) >= jui_host_token(sdk_token_control_height));
    }
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void large_text_does_not_overlap(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 200);
    entry_screen(two_lines, "Entry");
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_focus_width));
    uint32_t day = kit_node_of(&engine, slot_day);
    CHECK(test, sdk_top(engine.frame.point[day]) + height_of(slot_day) <= height_of(slot_act));
    CHECK_EQ_U64(test, height_of(slot_act), close_lines_height());
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void other_stacks_keep_their_gap(ctest_t *test) {
    static const Entry plain[] = {{false, true, "Column", 2}, {true, false, "Column", 2}};
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    for (uint32_t i = 0; i < sizeof plain / sizeof plain[0]; i++) {
        entry_screen(plain[i], "Entry");
        CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_gap));
    }
    entry_screen((Entry){true, true, "Row", 2}, "Entry");
    CHECK_EQ_U64(test, height_of(slot_act), jui_host_token(sdk_token_control_height));
    CHECK_EQ_U64(test, height_of(slot_name), height_of(slot_day));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void heading_screen(void) {
    static const uint32_t parts[] = {slot_name, slot_day};
    static const uint32_t cells[] = {slot_text};
    entry_screen((Entry){true, true, "Column", 0}, "Entry");
    kit_component(&engine, slot_day, "day", "Row");
    add_words(slot_text, "first_day", "Friday");
    kit_children(&engine, slot_day, cells, 1);
    kit_children(&engine, slot_stack, parts, 2);
    jui_engine_frame(&engine);
}

static void a_heading_above_a_row_keeps_its_gap(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    heading_screen();
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_gap));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void a_column_of_less_than_two_texts_is_one_line(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    for (uint32_t lines = 0; lines < 2; lines++) {
        entry_screen((Entry){true, true, "Column", lines}, "Entry");
        CHECK_EQ_U64(test, height_of(slot_act), jui_host_token(sdk_token_control_height));
    }
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void beside_screen(void) {
    static const uint32_t cells[] = {slot_stack, slot_text};
    entry_screen(two_lines, "Entry");
    kit_component(&engine, slot_row, "row", "Row");
    add_words(slot_text, "time", "21:30");
    kit_children(&engine, slot_row, cells, 2);
    kit_child_at(&engine, slot_act, "child", slot_row);
    jui_engine_frame(&engine);
}

static void lines_beside_a_time_touch(ctest_t *test) {
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    beside_screen();
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_focus_width));
    CHECK_EQ_U64(test, height_of(slot_act), close_lines_height());
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static uint32_t gap_between(uint32_t first, uint32_t second) {
    uint32_t one = kit_node_of(&engine, first);
    uint32_t two = kit_node_of(&engine, second);
    return sdk_top(engine.frame.point[two]) - sdk_top(engine.frame.point[one]) - sdk_height(engine.frame.size[one]);
}

static void flush_button_screen(uint32_t child) {
    static const uint32_t top[] = {slot_act};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 300, 300);
    kit_component(&engine, slot_root, "root", "Column");
    apply_rows(slot_root);
    kit_children(&engine, slot_root, top, 1);
    kit_component(&engine, slot_act, "act", "Button");
    kit_text(&engine, slot_act, "variant", "borderless");
    kit_child_at(&engine, slot_act, "child", child);
}

static void name_and_caption_touch_with_a_bar_below(ctest_t *test) {
    static const uint32_t inner_kids[] = {slot_name, slot_day};
    static const uint32_t row_kids[] = {slot_inner, slot_figure};
    static const uint32_t outer_kids[] = {slot_row, slot_bar};
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    flush_button_screen(slot_outer);
    kit_component(&engine, slot_outer, "outer", "Column");
    kit_component(&engine, slot_inner, "inner", "Column");
    add_words(slot_name, "name", "Entry");
    add_words(slot_day, "day", "Friday");
    kit_children(&engine, slot_inner, inner_kids, 2);
    add_words(slot_figure, "figure", "12");
    kit_component(&engine, slot_row, "row", "Row");
    kit_children(&engine, slot_row, row_kids, 2);
    kit_component(&engine, slot_bar, "bar", "Divider");
    kit_children(&engine, slot_outer, outer_kids, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_focus_width));
    CHECK_EQ_U64(test, gap_between(slot_row, slot_bar), jui_host_token(sdk_token_gap));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void name_over_a_row_of_texts_touches(ctest_t *test) {
    static const uint32_t row_kids[] = {slot_time, slot_dot, slot_figure};
    static const uint32_t outer_kids[] = {slot_name, slot_row};
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    flush_button_screen(slot_outer);
    kit_component(&engine, slot_outer, "outer", "Column");
    add_words(slot_name, "name", "Entry");
    kit_component(&engine, slot_row, "row", "Row");
    add_words(slot_time, "time", "21:00");
    add_words(slot_dot, "dot", "·");
    add_words(slot_figure, "figure", "12");
    kit_children(&engine, slot_row, row_kids, 3);
    kit_children(&engine, slot_outer, outer_kids, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, gap_between(slot_name, slot_row), jui_host_token(sdk_token_focus_width));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void a_row_with_an_icon_keeps_its_gap(ctest_t *test) {
    static const uint32_t row_kids[] = {slot_dot, slot_time};
    static const uint32_t outer_kids[] = {slot_name, slot_row};
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    flush_button_screen(slot_outer);
    kit_component(&engine, slot_outer, "outer", "Column");
    add_words(slot_name, "name", "Entry");
    kit_component(&engine, slot_row, "row", "Row");
    kit_component(&engine, slot_dot, "dot", "Icon");
    kit_text(&engine, slot_dot, "name", "info");
    add_words(slot_time, "time", "21:00");
    kit_children(&engine, slot_row, row_kids, 2);
    kit_children(&engine, slot_outer, outer_kids, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, gap_between(slot_name, slot_row), jui_host_token(sdk_token_gap));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

static void a_column_of_texts_deeper_inside_keeps_its_gap(ctest_t *test) {
    static const uint32_t inner_kids[] = {slot_name, slot_day};
    static const uint32_t mid_kids[] = {slot_inner, slot_figure};
    static const uint32_t row_kids[] = {slot_mid};
    use_density(JUI_THEME_DENSITY_TOUCH, 100);
    flush_button_screen(slot_row);
    kit_component(&engine, slot_row, "row", "Row");
    kit_component(&engine, slot_mid, "mid", "Column");
    kit_component(&engine, slot_inner, "inner", "Column");
    add_words(slot_name, "name", "Entry");
    add_words(slot_day, "day", "Friday");
    kit_children(&engine, slot_inner, inner_kids, 2);
    add_words(slot_figure, "figure", "12");
    kit_children(&engine, slot_mid, mid_kids, 2);
    kit_children(&engine, slot_row, row_kids, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, gap_of_lines(), jui_host_token(sdk_token_gap));
    use_density(JUI_THEME_DENSITY_COMFORTABLE, 100);
}

CTEST_SUITE("rows",
           { "each_item_has_its_own_index_and_text", each_item_has_its_own_index_and_text },
           { "an_offset_counts_from_it", an_offset_counts_from_it },
           { "two_lines_touch", two_lines_touch },
           { "a_wrapped_name_and_the_day_touch", a_wrapped_name_and_the_day_touch },
           { "a_row_with_one_line_keeps_its_height", a_row_with_one_line_keeps_its_height },
           { "large_text_does_not_overlap", large_text_does_not_overlap },
           { "other_stacks_keep_their_gap", other_stacks_keep_their_gap },
           { "a_heading_above_a_row_keeps_its_gap", a_heading_above_a_row_keeps_its_gap },
           { "lines_beside_a_time_touch", lines_beside_a_time_touch },
           { "a_column_of_less_than_two_texts_is_one_line", a_column_of_less_than_two_texts_is_one_line },
           { "name_and_caption_touch_with_a_bar_below", name_and_caption_touch_with_a_bar_below },
           { "name_over_a_row_of_texts_touches", name_over_a_row_of_texts_touches },
           { "a_row_with_an_icon_keeps_its_gap", a_row_with_an_icon_keeps_its_gap },
           { "a_column_of_texts_deeper_inside_keeps_its_gap", a_column_of_texts_deeper_inside_keeps_its_gap })

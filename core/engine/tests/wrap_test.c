#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_row,
    slot_below,
    slot_part,
    slot_label = slot_part + 8,
    parts_cap = 8,
    name_bytes = 32,
    view_height = 844,
    phone = 390,
    widths_from = 240,
    widths_to = 1280,
    width_step = 13,
    buttons = 6,
    fields = 3,
    many = 300,
    narrow = 100,
    two = 2
};

static JuiEngine engine;
static uint32_t parts;
static const char *const labels[] = {"Issue", "Minutes (empty: 60)", "Steps (empty: 40)"};
static const char *const words[] = {"Start", "Reload the list", "Stop", "Open the log", "Approve", "Send back"};

static void open_row(uint32_t width) {
    static const uint32_t children[] = {slot_row, slot_below};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, two);
    kit_component(&engine, slot_row, "row", "Row");
    kit_component(&engine, slot_below, "below", "Text");
    kit_text(&engine, slot_below, "text", "Below");
    parts = 0;
}

static uint32_t add(const char *type) {
    char name[name_bytes];
    uint32_t slot = slot_part + parts;
    snprintf(name, sizeof name, "part%u", parts);
    kit_component(&engine, slot, name, type);
    parts++;
    return slot;
}

static void add_button(const char *text) {
    char name[name_bytes];
    uint32_t slot = add("Button");
    uint32_t label = slot_label + slot - slot_part;
    snprintf(name, sizeof name, "label%u", parts);
    kit_component(&engine, label, name, "Text");
    kit_text(&engine, label, "text", text);
    kit_child_at(&engine, slot, "child", label);
}

static void add_field(const char *label) {
    uint32_t slot = add("TextField");
    kit_text(&engine, slot, "label", label);
    kit_number(&engine, slot, "weight", 1);
}

static void draw(void) {
    uint32_t children[parts_cap];
    for (uint32_t i = 0; i < parts; i++) {
        children[i] = slot_part + i;
    }
    kit_children(&engine, slot_row, children, parts);
    jui_engine_frame(&engine);
}

static JuiRect box_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return (JuiRect){engine.frame.point[node], engine.frame.size[node]};
}

static uint32_t right_of(uint32_t slot) {
    return sdk_left(box_of(slot).point) + sdk_width(box_of(slot).size);
}

static uint32_t bottom_of(uint32_t slot) {
    return sdk_top(box_of(slot).point) + sdk_height(box_of(slot).size);
}

static bool starts_line(uint32_t slot) {
    return slot > slot_part && sdk_left(box_of(slot).point) <= sdk_left(box_of(slot - 1).point);
}

static void stands_after(ctest_t *test, uint32_t slot) {
    uint32_t gap = sdk_token(sdk_token_gap);
    if (starts_line(slot)) {
        CHECK(test, sdk_top(box_of(slot).point) >= bottom_of(slot - 1) + gap);
    } else if (slot > slot_part) {
        CHECK_EQ_U64(test, sdk_left(box_of(slot).point), right_of(slot - 1) + gap);
    }
}

static uint32_t lines_of(ctest_t *test, uint32_t width) {
    uint32_t lines = 1;
    for (uint32_t slot = slot_part; slot < slot_part + parts; slot++) {
        CHECK(test, right_of(slot) <= width);
        CHECK(test, bottom_of(slot) <= sdk_top(box_of(slot_below).point));
        stands_after(test, slot);
        lines += starts_line(slot) ? 1 : 0;
    }
    return lines;
}

static void form(uint32_t width) {
    open_row(width);
    kit_text(&engine, slot_row, "align", "end");
    for (uint32_t i = 0; i < fields; i++) {
        add_field(labels[i]);
    }
    add_button(words[0]);
    add_button(words[1]);
    draw();
}

static uint32_t label_width(uint32_t index) {
    JuiBytes text = {(const uint8_t *)labels[index], (uint32_t)strlen(labels[index])};
    return sdk_width(jui_host_text_size(text, sdk_style_caption, 0));
}

static void fields_beside_buttons_keep_their_labels(ctest_t *test) {
    uint32_t before = parts_cap;
    for (uint32_t width = widths_from; width <= widths_to; width += width_step) {
        form(width);
        uint32_t lines = lines_of(test, width);
        CHECK(test, lines <= before);
        before = lines;
        for (uint32_t i = 0; i < fields; i++) {
            uint32_t least = sdk_token(sdk_token_control_height) * jui_weight_floor;
            least = label_width(i) > least ? label_width(i) : least;
            CHECK(test, sdk_width(box_of(slot_part + i).size) >= (least < width ? least : width));
        }
    }
    CHECK_EQ_U64(test, before, 1);
}

static void a_row_of_buttons_goes_on_below(ctest_t *test) {
    uint32_t before = parts_cap;
    for (uint32_t width = widths_from; width <= widths_to; width += width_step) {
        open_row(width);
        for (uint32_t i = 0; i < buttons; i++) {
            add_button(words[i]);
        }
        draw();
        uint32_t lines = lines_of(test, width);
        CHECK(test, lines <= before);
        CHECK_EQ_U64(test, engine.frame.scroll_count, 0);
        before = lines;
    }
    CHECK_EQ_U64(test, before, 1);
}

static uint32_t width_of_all(void) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < parts; i++) {
        total += sdk_width(box_of(slot_part + i).size) + (i > 0 ? sdk_token(sdk_token_gap) : 0);
    }
    return total;
}

static void one_pixel_decides(ctest_t *test) {
    open_row(widths_to);
    add_button(words[0]);
    add_button(words[1]);
    draw();
    uint32_t exact = width_of_all();
    kit_viewport(&engine, exact, view_height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, lines_of(test, exact), 1);
    kit_viewport(&engine, exact - 1, view_height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, lines_of(test, exact - 1), two);
}

static void each_line_is_justified_and_aligned(ctest_t *test) {
    open_row(widths_to);
    kit_text(&engine, slot_row, "justify", "end");
    kit_text(&engine, slot_row, "align", "end");
    add_button(words[0]);
    add_button(words[1]);
    draw();
    uint32_t narrow = width_of_all() - 1;
    kit_viewport(&engine, narrow, view_height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, right_of(slot_part), narrow);
    CHECK_EQ_U64(test, right_of(slot_part + 1), narrow);
    CHECK(test, sdk_top(box_of(slot_part + 1).point) > bottom_of(slot_part));
}

static void a_low_row_with_two_lines_scrolls_down(ctest_t *test) {
    form(phone);
    kit_component(&engine, slot_row, "row", "Row");
    kit_number(&engine, slot_row, "weight", 1);
    kit_viewport(&engine, phone, view_height / parts_cap);
    draw();
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, 0);
    CHECK(test, scroll != 0 && scroll->axis == sdk_axis_vertical);
    CHECK(test, right_of(slot_part + 4) <= phone);
}

static void three_hundred_lines_stand_below_each_other(ctest_t *test) {
    static uint32_t children[many];
    open_row(narrow);
    kit_component(&engine, slot_part, "part", "Text");
    kit_text(&engine, slot_part, "text", words[1]);
    for (uint32_t i = 0; i < many; i++) {
        children[i] = slot_part;
    }
    kit_children(&engine, slot_row, children, many);
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    uint32_t row = kit_node_of(&engine, slot_row);
    uint32_t last = frame->first[row] + frame->count[row] - 1;
    CHECK_EQ_U64(test, frame->count[row], many);
    CHECK_EQ_U64(test, sdk_height(frame->flow[last]), many - 1);
    CHECK_EQ_U64(test, sdk_top(frame->point[last]) - sdk_top(frame->point[last - 1]), sdk_height(frame->size[last]) + sdk_token(sdk_token_gap));
}

static void an_empty_part_after_a_full_line_adds_no_way(ctest_t *test) {
    open_row(narrow);
    kit_text(&engine, add("Text"), "text", "A text that is long enough to need the whole line for itself, and some words more");
    kit_number(&engine, slot_part, "weight", 1);
    add("Row");
    add_button("Retry");
    static const uint32_t children[] = {slot_part, slot_part + 1, slot_part + 2};
    kit_children(&engine, slot_row, children, parts);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_width(engine.frame.size[kit_node_of(&engine, slot_part)]), narrow);
    CHECK_EQ_U64(test, engine.frame.scroll_count, 0);
}

CTEST_SUITE("wrap",
            {"an_empty_part_after_a_full_line_adds_no_way", an_empty_part_after_a_full_line_adds_no_way},
            {"three_hundred_lines_stand_below_each_other", three_hundred_lines_stand_below_each_other},
            {"fields_beside_buttons_keep_their_labels", fields_beside_buttons_keep_their_labels},
            {"a_row_of_buttons_goes_on_below", a_row_of_buttons_goes_on_below},
            {"one_pixel_decides", one_pixel_decides},
            {"each_line_is_justified_and_aligned", each_line_is_justified_and_aligned},
            {"a_low_row_with_two_lines_scrolls_down", a_low_row_with_two_lines_scrolls_down})

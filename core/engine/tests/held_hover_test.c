#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_text,
    slot_second,
    slot_second_text,
    slot_row,
    screen_width = 300,
    screen_height = 200,
    item_count = 3,
    first_id = 100,
    new_id = 900,
    outside_x = 290,
    outside_y = 190,
    drag_across = 60,
    path_bytes = 48,
    step_us = 20000,
    halves = 2,
    box_mask = (1U << sdk_variant_shift) - 1,
    style_rest = sdk_box_button,
    style_hover = sdk_box_button | sdk_variant_hover << sdk_variant_shift,
    style_pressed = sdk_box_button | sdk_variant_pressed << sdk_variant_shift,
    style_held = sdk_box_button | (sdk_variant_hover | sdk_variant_pressed) << sdk_variant_shift,
    thumb_hover = sdk_box_check_on | sdk_variant_hover << sdk_variant_shift
};

static JuiEngine engine;
static uint64_t clock_us;

static void reset_list(bool with_ids, uint32_t count, uint32_t front_id) {
    char path[path_bytes];
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_length(&engine, "/items", count);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/items/%u/label", i);
        kit_data_text(&engine, path, i == 0 && front_id != 0 ? "New" : "Item");
        if (with_ids) {
            uint32_t shift = front_id != 0 ? 1 : 0;
            uint32_t identity = i == 0 && front_id != 0 ? front_id : first_id + i - shift;
            snprintf(path, sizeof path, "/items/%u/id", i);
            kit_data_number(&engine, path, identity);
        }
    }
    jui_engine_frame(&engine);
}

static void open_buttons(bool with_ids) {
    clock_us = 100000;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_text);
    kit_action(&engine, slot_item, "chosen", "/total");
    kit_component(&engine, slot_text, "label", "Text");
    kit_bound(&engine, slot_text, "text", "label");
    reset_list(with_ids, item_count, 0);
}

static void open_pair_buttons(void) {
    static const uint32_t kids[] = {slot_item, slot_second};
    clock_us = 100000;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_row, "/items");
    kit_component(&engine, slot_row, "row", "Row");
    kit_children(&engine, slot_row, kids, 2);
    kit_component(&engine, slot_item, "first", "Button");
    kit_child_at(&engine, slot_item, "child", slot_text);
    kit_action(&engine, slot_item, "pick_first", "/total");
    kit_component(&engine, slot_text, "first_label", "Text");
    kit_text(&engine, slot_text, "text", "One");
    kit_component(&engine, slot_second, "second", "Button");
    kit_child_at(&engine, slot_second, "child", slot_second_text);
    kit_action(&engine, slot_second, "pick_second", "/total");
    kit_component(&engine, slot_second_text, "second_label", "Text");
    kit_text(&engine, slot_second_text, "text", "Two");
    reset_list(true, item_count, 0);
}

static void open_sliders(void) {
    char path[path_bytes];
    clock_us = 100000;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "slider", "Slider");
    kit_bound(&engine, slot_item, "value", "value");
    kit_number(&engine, slot_item, "min", 0);
    kit_number(&engine, slot_item, "max", 100);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_length(&engine, "/items", item_count);
    for (uint32_t i = 0; i < item_count; i++) {
        snprintf(path, sizeof path, "/items/%u/id", i);
        kit_data_number(&engine, path, first_id + i);
        snprintf(path, sizeof path, "/items/%u/value", i);
        kit_data_number(&engine, path, 20);
    }
    jui_engine_frame(&engine);
}

static bool find_box(uint32_t slot, uint32_t index, uint32_t kind, JuiDraw *out) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool match = draw->kind == jui_draw_rect && (draw->style & box_mask) == kind;
        if (!match || frame->index[draw->node] != index) {
            continue;
        }
        if (slot == jui_row_none || frame->row[draw->node] == slot) {
            *out = *draw;
            return true;
        }
    }
    return false;
}

static uint32_t box_style(uint32_t index) {
    JuiDraw draw = {0};
    return find_box(jui_row_none, index, sdk_box_button, &draw) ? draw.style : UINT32_MAX;
}

static uint32_t slot_style(uint32_t slot, uint32_t index) {
    JuiDraw draw = {0};
    return find_box(slot, index, sdk_box_button, &draw) ? draw.style : UINT32_MAX;
}

static void pointer_to(uint32_t phase, const JuiDraw *box) {
    uint32_t left = sdk_left(box->point) + sdk_width(box->size) / halves;
    uint32_t top = sdk_top(box->point) + sdk_height(box->size) / halves;
    kit_pointer_at(&engine, phase, (KitPlace){left, top, clock_us += step_us});
    jui_engine_frame(&engine);
}

static void pointer_xy(uint32_t phase, uint32_t left, uint32_t top) {
    kit_pointer_at(&engine, phase, (KitPlace){left, top, clock_us += step_us});
    jui_engine_frame(&engine);
}

static uint32_t sent_actions(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < outbox.length;) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        count += header.kind == records_kind_action ? 1 : 0;
        offset += header.length;
    }
    return count;
}

static int32_t slider_value(uint32_t index) {
    JuiDraw draw = {0};
    if (!find_box(jui_row_none, index, sdk_box_check_on, &draw)) {
        return INT32_MIN;
    }
    jui_frame_enter(&engine);
    return sdk_number(draw.node, jui_basic_slider_value);
}

static void press_first_move_to_second_leaves_second_at_rest(ctest_t *test) {
    JuiDraw first = {0};
    JuiDraw second = {0};
    open_buttons(true);
    CHECK(test, find_box(jui_row_none, 0, sdk_box_button, &first));
    CHECK(test, find_box(jui_row_none, 1, sdk_box_button, &second));
    pointer_to(records_pointer_move, &first);
    CHECK_EQ_U64(test, box_style(0), style_hover);
    CHECK_EQ_U64(test, box_style(1), style_rest);
    jui_engine_outbox_clear(&engine);
    pointer_to(records_pointer_down, &first);
    CHECK_EQ_U64(test, box_style(0), style_held);
    pointer_to(records_pointer_move, &second);
    CHECK_EQ_U64(test, box_style(0), style_pressed);
    CHECK_EQ_U64(test, box_style(1), style_rest);
    CHECK_EQ_U64(test, box_style(2), style_rest);
    pointer_to(records_pointer_up, &second);
    CHECK_EQ_U64(test, sent_actions(), 0);
    pointer_to(records_pointer_move, &second);
    CHECK_EQ_U64(test, box_style(1), style_hover);
}

static void move_back_to_first_and_release_sends_once(ctest_t *test) {
    JuiDraw first = {0};
    JuiDraw second = {0};
    open_buttons(true);
    CHECK(test, find_box(jui_row_none, 0, sdk_box_button, &first));
    CHECK(test, find_box(jui_row_none, 1, sdk_box_button, &second));
    pointer_to(records_pointer_move, &first);
    jui_engine_outbox_clear(&engine);
    pointer_to(records_pointer_down, &first);
    pointer_to(records_pointer_move, &second);
    CHECK_EQ_U64(test, box_style(1), style_rest);
    pointer_to(records_pointer_move, &first);
    CHECK_EQ_U64(test, box_style(0), style_held);
    pointer_to(records_pointer_up, &first);
    CHECK_EQ_U64(test, sent_actions(), 1);
}

static void move_out_of_list_and_back_to_third_no_hover(ctest_t *test) {
    JuiDraw first = {0};
    JuiDraw third = {0};
    open_buttons(true);
    CHECK(test, find_box(jui_row_none, 0, sdk_box_button, &first));
    CHECK(test, find_box(jui_row_none, 2, sdk_box_button, &third));
    pointer_to(records_pointer_move, &first);
    jui_engine_outbox_clear(&engine);
    pointer_to(records_pointer_down, &first);
    pointer_xy(records_pointer_move, outside_x, outside_y);
    CHECK_EQ_U64(test, box_style(0), style_pressed);
    pointer_to(records_pointer_move, &third);
    CHECK_EQ_U64(test, box_style(0), style_pressed);
    CHECK_EQ_U64(test, box_style(1), style_rest);
    CHECK_EQ_U64(test, box_style(2), style_rest);
    pointer_to(records_pointer_up, &third);
    CHECK_EQ_U64(test, sent_actions(), 0);
}

static uint32_t find_row_of(uint32_t index, uint32_t order) {
    const JuiFrame *frame = &engine.frame;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool match = draw->kind == jui_draw_rect && (draw->style & box_mask) == sdk_box_button;
        if (match && frame->index[draw->node] == index) {
            if (seen == order) {
                return frame->row[draw->node];
            }
            seen++;
        }
    }
    return jui_row_none;
}

static void two_buttons_in_item_no_hover_on_other(ctest_t *test) {
    JuiDraw one = {0};
    JuiDraw two = {0};
    JuiDraw next_one = {0};
    open_pair_buttons();
    uint32_t first_row = find_row_of(0, 0);
    uint32_t second_row = find_row_of(0, 1);
    CHECK(test, first_row != jui_row_none && second_row != jui_row_none && first_row != second_row);
    CHECK(test, find_box(first_row, 0, sdk_box_button, &one));
    CHECK(test, find_box(second_row, 0, sdk_box_button, &two));
    CHECK(test, find_box(first_row, 1, sdk_box_button, &next_one));
    pointer_to(records_pointer_move, &one);
    pointer_to(records_pointer_down, &one);
    pointer_to(records_pointer_move, &two);
    CHECK_EQ_U64(test, slot_style(first_row, 0), style_pressed);
    CHECK_EQ_U64(test, slot_style(second_row, 0), style_rest);
    pointer_to(records_pointer_move, &next_one);
    CHECK_EQ_U64(test, slot_style(first_row, 1), style_rest);
    CHECK_EQ_U64(test, slot_style(first_row, 0), style_pressed);
    pointer_to(records_pointer_up, &next_one);
}

static void new_item_in_front_while_held(ctest_t *test) {
    JuiDraw first = {0};
    JuiDraw third = {0};
    open_buttons(true);
    CHECK(test, find_box(jui_row_none, 0, sdk_box_button, &first));
    pointer_to(records_pointer_move, &first);
    pointer_to(records_pointer_down, &first);
    reset_list(true, item_count + 1, new_id);
    CHECK_EQ_U64(test, box_style(0), style_rest);
    CHECK_EQ_U64(test, box_style(1), style_held);
    CHECK_EQ_U64(test, box_style(2), style_rest);
    CHECK_EQ_U64(test, box_style(3), style_rest);
    CHECK(test, find_box(jui_row_none, 0, sdk_box_button, &first));
    CHECK(test, find_box(jui_row_none, 2, sdk_box_button, &third));
    pointer_to(records_pointer_move, &first);
    CHECK_EQ_U64(test, box_style(0), style_rest);
    CHECK_EQ_U64(test, box_style(1), style_pressed);
    pointer_to(records_pointer_move, &third);
    CHECK_EQ_U64(test, box_style(2), style_rest);
    CHECK_EQ_U64(test, box_style(1), style_pressed);
    pointer_to(records_pointer_up, &third);
}

static void free_hover_lights_each_in_turn(ctest_t *test) {
    JuiDraw boxes[item_count];
    open_buttons(true);
    for (uint32_t i = 0; i < item_count; i++) {
        CHECK(test, find_box(jui_row_none, i, sdk_box_button, &boxes[i]));
    }
    for (uint32_t i = 0; i < item_count; i++) {
        pointer_to(records_pointer_move, &boxes[i]);
        for (uint32_t j = 0; j < item_count; j++) {
            CHECK_EQ_U64(test, box_style(j), j == i ? style_hover : style_rest);
        }
    }
}

static void slider_drag_over_next_item_does_not_light_next(ctest_t *test) {
    JuiDraw thumb = {0};
    JuiDraw next = {0};
    open_sliders();
    CHECK(test, find_box(jui_row_none, 0, sdk_box_check_on, &thumb));
    CHECK(test, find_box(jui_row_none, 1, sdk_box_check_on, &next));
    int32_t before = slider_value(0);
    pointer_to(records_pointer_move, &thumb);
    pointer_to(records_pointer_down, &thumb);
    uint32_t next_y = sdk_top(next.point) + sdk_height(next.size) / halves;
    pointer_xy(records_pointer_move, sdk_left(thumb.point) + drag_across, next_y);
    CHECK(test, slider_value(0) > before);
    CHECK(test, find_box(jui_row_none, 1, sdk_box_check_on, &next));
    CHECK_EQ_U64(test, next.style & thumb_hover, sdk_box_check_on);
    pointer_xy(records_pointer_up, sdk_left(thumb.point) + drag_across, next_y);
}

CTEST_SUITE("held_hover",
            { "press_first_move_to_second_leaves_second_at_rest", press_first_move_to_second_leaves_second_at_rest },
            { "move_back_to_first_and_release_sends_once", move_back_to_first_and_release_sends_once },
            { "move_out_of_list_and_back_to_third_no_hover", move_out_of_list_and_back_to_third_no_hover },
            { "two_buttons_in_item_no_hover_on_other", two_buttons_in_item_no_hover_on_other },
            { "new_item_in_front_while_held", new_item_in_front_while_held },
            { "free_hover_lights_each_in_turn", free_hover_lights_each_in_turn },
            { "slider_drag_over_next_item_does_not_light_next", slider_drag_over_next_item_does_not_light_next })

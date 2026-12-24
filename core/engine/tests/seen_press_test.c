#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_head,
    slot_title,
    slot_list,
    slot_item,
    slot_label,
    slot_level,
    view_width = 300,
    view_height = 400,
    tall_height = 8000,
    across = 21,
    halves = 2,
    text_bytes = 32,
    row_cap = 200,
    few = 4,
    lists = 6,
    frame_us = 16000,
    tap_us = 60000,
    seen_us = jui_shown_us,
    kept_us = 40000,
    settled_us = 1000000,
    head_name = 1000,
    first_level = 90,
    far_across = 121
};

static JuiEngine engine;
static uint64_t now;
static char path[text_bytes];
static char text[text_bytes];

static void step(uint64_t span) {
    now += span;
    kit_tick(&engine, now);
    jui_engine_frame(&engine);
}

static void rows_from(uint32_t first, uint32_t count) {
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        snprintf(text, sizeof text, "row-%u.", first + i);
        kit_data_text(&engine, path, text);
    }
}

static void button(uint32_t slot, const char *name, uint32_t label) {
    kit_component(&engine, slot, name, "Button");
    kit_child_at(&engine, slot, "child", label);
}

static void page(void) {
    static const uint32_t children[] = {slot_head, slot_list};
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    button(slot_head, "head", slot_title);
    kit_action(&engine, slot_head, "pick", "/head");
    kit_component(&engine, slot_title, "title", "Text");
    kit_text(&engine, slot_title, "text", "Head");
    kit_component(&engine, slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 1);
    kit_template(&engine, slot_list, slot_item, "/rows");
    button(slot_item, "item", slot_label);
    kit_action(&engine, slot_item, "pick", "id");
    kit_component(&engine, slot_label, "label", "Text");
    kit_bound(&engine, slot_label, "text", "id");
}

static void screen(uint32_t height, uint32_t first, uint32_t count) {
    now = 0;
    jui_engine_init(&engine);
    kit_viewport(&engine, view_width, height);
    page();
    snprintf(text, sizeof text, "row-%u.", head_name);
    kit_data_text(&engine, "/head", text);
    rows_from(first, count);
    step(settled_us);
    step(settled_us);
    jui_engine_outbox_clear(&engine);
}

static uint32_t picked(void) {
    JuiBytes sent = jui_engine_outbox(&engine);
    uint32_t name = 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i + few < sent.length; i++) {
        if (memcmp(sent.bytes + i, "row-", few) == 0) {
            count++;
            name = 0;
            for (uint32_t digit = i + few; digit < sent.length && sent.bytes[digit] != '.'; digit++) {
                name = name * 10 + sent.bytes[digit] - '0';
            }
        }
    }
    jui_engine_outbox_clear(&engine);
    return count == 1 ? name : 0;
}

static uint32_t tap(uint32_t top, uint64_t after) {
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + after});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){across, top, now + after + tap_us});
    step(after + tap_us);
    return picked();
}

static uint32_t middle(uint32_t target) {
    JuiRect rect = engine.frame.targets[target].rect;
    return sdk_top(rect.point) + sdk_height(rect.size) / halves;
}

static void a_finger_means_what_was_there_before_the_news(ctest_t *test) {
    screen(view_height, 1, 3);
    uint32_t second = middle(2);
    CHECK_EQ_U64(test, tap(second, frame_us), 2);
    step(settled_us);
    rows_from(0, few);
    step(frame_us);
    CHECK_EQ_U64(test, tap(second, seen_us - 1), 2);
    screen(view_height, 1, 3);
    rows_from(0, few);
    CHECK_EQ_U64(test, tap(second, frame_us), 2);
}

static void what_was_read_is_pressed_as_it_stands(ctest_t *test) {
    screen(view_height, 1, 3);
    uint32_t second = middle(2);
    rows_from(0, few);
    step(frame_us);
    CHECK_EQ_U64(test, tap(second, seen_us), 1);
}

static void a_row_that_went_gives_nothing_to_its_neighbour(ctest_t *test) {
    screen(view_height, 1, few);
    uint32_t first = middle(1);
    rows_from(2, 3);
    step(frame_us);
    CHECK_EQ_U64(test, tap(first, frame_us), 0);
    step(settled_us);
    CHECK_EQ_U64(test, tap(first, frame_us), 2);
}

static void a_stream_is_judged_by_an_old_picture(ctest_t *test) {
    enum {
        first = 150,
        steps = 40,
        late = (seen_us + kept_us) / frame_us + 1,
        early = (seen_us - kept_us) / frame_us - 1
    };
    screen(view_height, first, few);
    uint32_t top = middle(1);
    for (uint32_t i = 1; i <= steps; i++) {
        rows_from(first - i, few + i);
        step(frame_us);
    }
    uint32_t name = tap(top, 0);
    CHECK(test, name >= first - steps + early);
    CHECK(test, name <= first - steps + late);
}

static void a_page_built_anew_takes_no_finger_at_once(ctest_t *test) {
    screen(view_height, 1, few);
    uint32_t first = middle(1);
    kit_delete(&engine);
    page();
    rows_from(5, few);
    step(frame_us);
    CHECK_EQ_U64(test, middle(1), first);
    CHECK_EQ_U64(test, tap(first, frame_us), 0);
    step(settled_us);
    CHECK_EQ_U64(test, tap(first, frame_us), 5);
}

static void what_a_list_hides_is_not_pressed(ctest_t *test) {
    screen(view_height, 1, row_cap / halves);
    JuiRect head = engine.frame.targets[0].rect;
    uint32_t edge = sdk_top(head.point) + sdk_height(head.size) - 1;
    kit_scroll(&engine, across, middle(2), (int32_t)(middle(2) - middle(1)) * 3 + 9);
    step(settled_us);
    kit_data_text(&engine, "/news", "one");
    step(frame_us);
    CHECK_EQ_U64(test, tap(edge, frame_us), head_name);
}

static void the_person_s_own_scroll_is_seen_at_once(ctest_t *test) {
    screen(view_height, 1, row_cap / halves);
    uint32_t top = middle(2);
    uint32_t row = middle(2) - middle(1);
    kit_data_text(&engine, "/news", "one");
    step(frame_us);
    kit_scroll(&engine, across, top, (int32_t)row * 2);
    step(frame_us);
    CHECK_EQ_U64(test, tap(top, frame_us), few);
}

static uint32_t further_list(uint32_t index) {
    enum {
        slots = 3
    };
    uint32_t slot = slot_label + index * slots;
    snprintf(path, sizeof path, "list-%u", index);
    kit_component(&engine, slot, path, "List");
    kit_number(&engine, slot, "weight", 1);
    kit_template(&engine, slot, slot + 1, "/rows");
    snprintf(path, sizeof path, "item-%u", index);
    button(slot + 1, path, slot + 2);
    snprintf(path, sizeof path, "label-%u", index);
    kit_component(&engine, slot + 2, path, "Text");
    kit_text(&engine, slot + 2, "text", "Row");
    return slot;
}

static void a_picture_with_too_much_on_it_judges_nothing(ctest_t *test) {
    screen(tall_height, 1, row_cap);
    uint32_t children[lists] = {slot_list};
    for (uint32_t i = 1; i < lists; i++) {
        children[i] = further_list(i);
    }
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, children, lists);
    step(settled_us);
    CHECK(test, engine.frame.target_count > jui_shown_cap);
    uint32_t second = middle(1);
    rows_from(0, row_cap);
    step(frame_us);
    CHECK_EQ_U64(test, tap(second, frame_us), 1);
}

static void level_first(bool first) {
    const uint32_t children[] = {first ? slot_level : slot_head, first ? slot_head : slot_level};
    kit_children(&engine, slot_root, children, 2);
}

static void level_screen(void) {
    screen(view_height, 1, few);
    kit_component(&engine, slot_level, "level", "Slider");
    kit_bound(&engine, slot_level, "value", "/level");
    kit_number(&engine, slot_level, "max", 100);
    kit_data_number(&engine, "/level", first_level);
    level_first(false);
    step(settled_us);
}

static uint32_t level_after_a_way_across(uint32_t top, uint64_t after) {
    kit_touch_at(&engine, records_pointer_down, (KitPlace){across, top, now + after});
    step(after);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){far_across, top, now + frame_us});
    step(frame_us);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){far_across, top, now + frame_us});
    step(frame_us);
    jui_frame_enter(&engine);
    return (uint32_t)sdk_number(kit_node_of(&engine, slot_level), jui_basic_slider_value);
}

static void a_slider_that_came_under_the_finger_does_not_take_it(ctest_t *test) {
    level_screen();
    uint32_t top = middle(0);
    level_first(true);
    step(frame_us);
    CHECK_EQ_U64(test, level_after_a_way_across(top, frame_us), first_level);
    level_screen();
    level_first(true);
    step(frame_us);
    CHECK(test, level_after_a_way_across(top, seen_us) < first_level);
}

static bool said_changed(void) {
    return engine.notices[engine.surface].said == jui_said_changed;
}

static uint32_t click(uint32_t top, uint64_t after) {
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){across, top, now + after});
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){across, top, now + after});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){across, top, now + after + tap_us});
    step(after + tap_us);
    return picked();
}

static void a_mouse_waits_for_the_person_to_see_the_news(ctest_t *test) {
    screen(view_height, 1, 3);
    uint32_t second = middle(2);
    rows_from(0, few);
    step(frame_us);
    CHECK_EQ_U64(test, click(second, frame_us), 0);
    CHECK(test, said_changed());
    CHECK_EQ_U64(test, click(second, settled_us), 1);
    screen(view_height, 1, 3);
    rows_from(0, few);
    step(frame_us);
    CHECK_EQ_U64(test, click(middle(0), frame_us), head_name);
    CHECK(test, !said_changed());
}

static void lifted(uint32_t top, uint32_t left) {
    screen(view_height, 1, 3);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){across, top, now});
    rows_from(0, few);
    step(frame_us);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){left, top, now + tap_us});
}

static void a_click_whose_row_went_away_says_so(ctest_t *test) {
    screen(view_height, 1, 3);
    uint32_t second = middle(2);
    lifted(second, across);
    CHECK_EQ_U64(test, picked(), 0);
    CHECK(test, said_changed());
    lifted(second, view_width - 1);
    CHECK_EQ_U64(test, picked(), 0);
    CHECK(test, !said_changed());
}

CTEST_SUITE("seen_press",
            { "a_mouse_waits_for_the_person_to_see_the_news", a_mouse_waits_for_the_person_to_see_the_news },
            { "a_click_whose_row_went_away_says_so", a_click_whose_row_went_away_says_so },
            { "a_finger_means_what_was_there_before_the_news", a_finger_means_what_was_there_before_the_news },
            { "what_was_read_is_pressed_as_it_stands", what_was_read_is_pressed_as_it_stands },
            { "a_row_that_went_gives_nothing_to_its_neighbour", a_row_that_went_gives_nothing_to_its_neighbour },
            { "a_stream_is_judged_by_an_old_picture", a_stream_is_judged_by_an_old_picture },
            { "a_page_built_anew_takes_no_finger_at_once", a_page_built_anew_takes_no_finger_at_once },
            { "what_a_list_hides_is_not_pressed", what_a_list_hides_is_not_pressed },
            { "the_person_s_own_scroll_is_seen_at_once", the_person_s_own_scroll_is_seen_at_once },
            { "a_picture_with_too_much_on_it_judges_nothing", a_picture_with_too_much_on_it_judges_nothing },
            { "a_slider_that_came_under_the_finger_does_not_take_it", a_slider_that_came_under_the_finger_does_not_take_it })

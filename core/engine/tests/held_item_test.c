#include <stdio.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_text,
    item_total = 60,
    first_id = 100,
    new_id = 900,
    screen_width = 300,
    screen_height = 400,
    wheel = 400,
    deep = 220,
    middle = 20,
    path_bytes = 48,
    few_steps = 14,
    nowhere = 100000
};

typedef struct {
    bool across;
    bool finger;
    uint32_t scrolled;
} Page;

static JuiEngine engine;

static void put_rows(uint32_t in_front_of) {
    char path[path_bytes];
    uint32_t added = in_front_of < item_total ? 1 : 0;
    kit_data_length(&engine, "/rows", item_total + added);
    for (uint32_t i = 0; i < item_total + added; i++) {
        uint32_t identity = first_id + i - (i > in_front_of ? added : 0);
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, i == in_front_of ? new_id : identity);
    }
    jui_engine_frame(&engine);
}

static void open_page(const Page *page) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_text(&engine, slot_root, "direction", page->across ? "horizontal" : "vertical");
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_text);
    kit_action(&engine, slot_item, "chosen", "/total");
    kit_component(&engine, slot_text, "text", "Text");
    kit_text(&engine, slot_text, "text", "Part");
    put_rows(item_total);
    if (page->across) {
        kit_scroll_sideways(&engine, middle, middle, (int32_t)page->scrolled);
    } else {
        kit_scroll(&engine, middle, middle, (int32_t)page->scrolled);
    }
    jui_engine_frame(&engine);
}

static void point_at(const Page *page, uint32_t phase, uint64_t time) {
    KitPlace place = {page->across ? deep : middle, page->across ? middle : deep, time};
    if (page->finger) {
        kit_touch_at(&engine, phase, place);
    } else {
        kit_pointer_at(&engine, phase, place);
    }
    jui_engine_frame(&engine);
}

static int64_t start_of(const Page *page, uint32_t node) {
    JuiShift shift = jui_frame_content_shift(&engine.frame, node);
    SdkPoint point = engine.frame.point[node];
    return page->across ? (int64_t)sdk_left(point) - shift.across : (int64_t)sdk_top(point) - shift.down;
}

static int64_t place_of(const Page *page, uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot_root);
    for (uint32_t node = frame->first[list]; node < frame->first[list] + frame->count[list]; node++) {
        if (frame->index[node] == index && !jui_frame_hidden(frame, node)) {
            return start_of(page, node);
        }
    }
    return nowhere;
}

static uint32_t under(const Page *page) {
    uint32_t index = 0;
    while (index + 1 < item_total && (place_of(page, index + 1) <= deep || place_of(page, index) == nowhere)) {
        index++;
    }
    return index;
}

static const Page pages[] = {
    {false, true, wheel}, {false, false, wheel}, {true, true, wheel}, {true, false, wheel}, {false, true, nowhere}, {true, true, nowhere}
};

static const Page tops[] = {{false, true, 0}, {false, false, 0}, {true, true, 0}, {true, false, 0}};

static void comes_while_it_is_down(ctest_t *test, const Page *page, uint32_t before_it) {
    open_page(page);
    uint32_t held = under(page);
    int64_t place = place_of(page, held);
    CHECK(test, place > 0 && place <= deep);
    point_at(page, records_pointer_down, 1);
    CHECK(test, engine.press.place.row != jui_row_none);
    put_rows(held - before_it);
    CHECK_EQ_I64(test, place_of(page, held + 1), place);
    put_rows(item_total);
    CHECK_EQ_I64(test, place_of(page, held), place);
}

static void what_a_finger_is_on_stays(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        comes_while_it_is_down(test, &pages[i], 0);
        comes_while_it_is_down(test, &pages[i], 1);
    }
}

static void it_stays_at_the_very_start_too(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof tops / sizeof *tops; i++) {
        comes_while_it_is_down(test, &tops[i], 0);
        comes_while_it_is_down(test, &tops[i], 1);
    }
}

static int64_t moves_after_a_tap(const Page *page) {
    open_page(page);
    uint32_t held = under(page);
    int64_t place = place_of(page, held);
    point_at(page, records_pointer_down, 1);
    point_at(page, records_pointer_up, 2);
    put_rows(held);
    return place_of(page, held + 1) - place;
}

static void put_down(uint32_t held, uint32_t steps) {
    char path[path_bytes];
    for (uint32_t i = held; i <= held + steps; i++) {
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, i == held + steps ? first_id + held : first_id + i + 1);
    }
    jui_engine_frame(&engine);
}

static void sorted_away(ctest_t *test, const Page *page, uint32_t steps, uint32_t *followed) {
    open_page(page);
    uint32_t held = under(page);
    uint32_t read = held - 1;
    int64_t place = place_of(page, held);
    int64_t first = place_of(page, read);
    int64_t way = (place_of(page, held) - place_of(page, read)) * steps;
    int64_t view = page->across ? screen_width : screen_height;
    point_at(page, records_pointer_down, 1);
    put_down(held, steps);
    bool inside = way < view;
    followed[inside ? 1 : 0]++;
    CHECK_EQ_I64(test, place_of(page, inside ? held + steps : read), inside ? place : first);
}

static void it_is_followed_no_further_than_the_window(ctest_t *test) {
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t followed[2] = {0, 0};
        for (uint32_t steps = 1; steps < few_steps; steps++) {
            sorted_away(test, &(Page){i > 0, true, wheel}, steps, followed);
        }
        CHECK(test, followed[0] > 1 && followed[1] > 0);
    }
}

static uint32_t layouts(const Page *page, bool down) {
    open_page(page);
    uint32_t held = under(page);
    if (down) {
        point_at(page, records_pointer_down, 1);
    }
    uint32_t before = engine.builds;
    put_rows(held);
    return engine.builds - before;
}

static void a_hold_takes_two_layouts_more_and_none_without_a_finger(ctest_t *test) {
    CHECK_EQ_U64(test, layouts(&pages[0], false), 1);
    CHECK_EQ_U64(test, layouts(&pages[0], true), 3);
    open_page(&pages[0]);
    uint32_t before = engine.builds;
    jui_engine_frame(&engine);
    uint32_t still = engine.builds - before;
    point_at(&pages[0], records_pointer_down, 1);
    before = engine.builds;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.builds - before, still);
}

static void after_a_tap_it_stays_but_at_the_very_start(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        CHECK_EQ_I64(test, moves_after_a_tap(&pages[i]), 0);
    }
    for (uint32_t i = 0; i < sizeof tops / sizeof *tops; i++) {
        CHECK(test, moves_after_a_tap(&tops[i]) > 0);
    }
}

static void a_cancelled_finger_lets_it_go(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        open_page(&pages[i]);
        uint32_t held = under(&pages[i]);
        int64_t place = place_of(&pages[i], held);
        point_at(&pages[i], records_pointer_down, 1);
        point_at(&pages[i], records_pointer_cancel, 2);
        put_rows(held);
        CHECK_EQ_U64(test, place_of(&pages[i], held + 1) > place, pages[i].finger);
    }
}

static void with_no_finger_the_first_whole_one_stays(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof pages / sizeof *pages; i++) {
        open_page(&pages[i]);
        uint32_t first = 0;
        while (place_of(&pages[i], first) < 0 || place_of(&pages[i], first) == nowhere) {
            first++;
        }
        int64_t place = place_of(&pages[i], first);
        put_rows(first);
        CHECK_EQ_I64(test, place_of(&pages[i], first + 1), place);
        put_rows(item_total);
        CHECK_EQ_I64(test, place_of(&pages[i], first), place);
    }
}

static void a_finger_that_scrolls_holds_what_it_is_on_now(ctest_t *test) {
    const Page *page = &pages[0];
    open_page(page);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){middle, screen_height - middle, 1});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){middle, screen_height - 3 * middle, 2});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){middle, deep, 3});
    jui_engine_frame(&engine);
    uint32_t held = under(page);
    int64_t place = place_of(page, held);
    put_rows(held);
    CHECK_EQ_I64(test, place_of(page, held + 1), place);
    put_rows(held + 1);
    CHECK_EQ_I64(test, place_of(page, held), place);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){middle, deep - middle, 4});
    put_rows(item_total);
    CHECK_EQ_I64(test, place_of(page, held), place - middle);
}

CTEST_SUITE("held_item",
            {"a_cancelled_finger_lets_it_go", a_cancelled_finger_lets_it_go},
            {"a_finger_that_scrolls_holds_what_it_is_on_now", a_finger_that_scrolls_holds_what_it_is_on_now},
            {"what_a_finger_is_on_stays", what_a_finger_is_on_stays},
            {"it_stays_at_the_very_start_too", it_stays_at_the_very_start_too},
            {"it_is_followed_no_further_than_the_window", it_is_followed_no_further_than_the_window},
            {"a_hold_takes_two_layouts_more_and_none_without_a_finger", a_hold_takes_two_layouts_more_and_none_without_a_finger},
            {"with_no_finger_the_first_whole_one_stays", with_no_finger_the_first_whole_one_stays},
            {"after_a_tap_it_stays_but_at_the_very_start", after_a_tap_it_stays_but_at_the_very_start})

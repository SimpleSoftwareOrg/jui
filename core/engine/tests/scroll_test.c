#include <stdio.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    item_total = 40,
    key_home = records_key_named_base + 9,
    key_end = records_key_named_base + 10,
    key_page_down = records_key_named_base + 12,
    start_time = 1000000,
    move_time = 8000
};

static JuiEngine engine;
static char path[32];

static void items_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    jui_engine_frame(&engine);
}

static const JuiScroll *only_scroll(void) {
    return engine.frame.scroll_count == 1 ? &engine.frame.scrolls[0] : 0;
}

static uint32_t offset_now(void) {
    jui_engine_frame(&engine);
    const JuiScroll *scroll = only_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void wheel_clamps_to_the_content(ctest_t *test) {
    items_screen();
    const JuiScroll *scroll = only_scroll();
    CHECK(test, scroll != 0);
    if (scroll == 0) {
        return;
    }
    uint32_t limit = jui_scroll_limit(scroll);
    CHECK(test, limit > 0);
    kit_scroll(&engine, 50, 50, 30);
    CHECK_EQ_U64(test, offset_now(), 30);
    kit_scroll(&engine, 50, 50, 100000);
    CHECK_EQ_U64(test, offset_now(), limit);
    kit_scroll(&engine, 50, 50, -100000);
    CHECK_EQ_U64(test, offset_now(), 0);
    kit_scroll(&engine, 500, 500, 30);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void part_of_a_row_shifts_the_content(ctest_t *test) {
    items_screen();
    kit_scroll(&engine, 50, 50, 37);
    jui_engine_frame(&engine);
    const JuiScroll *scroll = only_scroll();
    CHECK(test, scroll != 0);
    if (scroll == 0) {
        return;
    }
    uint32_t item = engine.frame.first[scroll->node];
    CHECK(test, scroll->remainder > 0 && scroll->remainder < sdk_height(engine.frame.size[item]));
    CHECK_EQ_U64(test, scroll->remainder + engine.frame.shift[scroll->node], 37);
    JuiShift shift = jui_frame_content_shift(&engine.frame, item);
    CHECK_EQ_U64(test, shift.down, scroll->remainder);
    CHECK_EQ_U64(test, shift.across, 0);
    CHECK_EQ_U64(test, jui_frame_content_shift(&engine.frame, scroll->node).down, 0);
    SdkPoint inner = 0;
    CHECK(test, jui_frame_content_point(&engine.frame, item, sdk_point(50, 5), &inner));
    CHECK_EQ_U64(test, sdk_top(inner), 5 + scroll->remainder);
}

static void drag_follows_the_pointer_after_the_slop(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 146, start_time + move_time});
    CHECK_EQ_U64(test, offset_now(), 0);
    CHECK(test, !engine.drag.dragging);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    CHECK_EQ_U64(test, offset_now(), 50);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 60, start_time + 3 * move_time});
    CHECK_EQ_U64(test, offset_now(), 90);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 60, start_time + 4 * move_time});
    CHECK(test, jui_engine_animating(&engine));
    CHECK_EQ_U64(test, offset_now(), 90);
}

static void inertia_glides_and_stops(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 120, start_time + move_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 100, start_time + 2 * move_time});
    uint32_t released = offset_now();
    kit_tick(&engine, start_time + 3 * move_time);
    kit_tick(&engine, start_time + 5 * move_time);
    uint32_t glided = offset_now();
    CHECK(test, glided > released);
    for (uint32_t i = 0; i < 100 && jui_engine_animating(&engine); i++) {
        kit_tick(&engine, start_time + (6 + 4 * i) * move_time);
    }
    CHECK(test, !jui_engine_animating(&engine));
    CHECK(test, offset_now() > glided);
}

static void keys_page_and_jump(ctest_t *test) {
    items_screen();
    uint32_t limit = jui_scroll_limit(only_scroll());
    kit_key(&engine, key_page_down, 0);
    CHECK_EQ_U64(test, offset_now(), 160);
    kit_key(&engine, key_end, 0);
    CHECK_EQ_U64(test, offset_now(), limit);
    kit_key(&engine, key_home, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
}

CTEST_SUITE("scroll",
           { "wheel_clamps_to_the_content", wheel_clamps_to_the_content },
           { "part_of_a_row_shifts_the_content", part_of_a_row_shifts_the_content },
           { "drag_follows_the_pointer_after_the_slop", drag_follows_the_pointer_after_the_slop },
           { "inertia_glides_and_stops", inertia_glides_and_stops },
           { "keys_page_and_jump", keys_page_and_jump })

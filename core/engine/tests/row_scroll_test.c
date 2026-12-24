#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_rows,
    rows_catalog = 1,
    rows_hash = 0x8007e,
    line = 20,
    shown = 10,
    many = 100000,
    page_rows = 8,
    width = 400,
    bar_x = width - 4,
    body_x = 50,
    top_y = line + 6,
    low_y = line * (shown + 1) - 1,
    track_y = 200,
    far_y = 290,
    finger_step = 7,
    step_us = 16000,
    text_width = 1000,
    room_width = 390,
    strip_y = line * (shown + 1) - 4,
    strip_x = 20,
    strip_far = 399
};

static JuiEngine engine;
static uint32_t count;
static uint32_t asked;
static bool wide;
static uint32_t side;
static uint32_t moved_across;

static SdkSize rows_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(width, line * (shown + 1)) : 0;
}

static void rows_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkRows rows = {sdk_state(node), shown, count};
    sdk_scroll_rows(node, sdk_point(sdk_left(point), sdk_top(point) + line), sdk_size(sdk_width(size), line * shown), &rows);
    SdkRows places = {side, room_width, wide ? text_width : room_width};
    sdk_scroll_across(node, point, sdk_size(room_width, sdk_height(size)), &places);
}

static uint32_t rows_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_across) {
        side = argument;
        moved_across++;
        return 1;
    }
    if (kind == sdk_event_scroll && wide && (argument & sdk_scroll_sideways) != 0) {
        side += argument & sdk_pack_mask;
        return argument & sdk_pack_mask;
    }
    if (kind != sdk_event_rows) {
        return 0;
    }
    asked++;
    sdk_set_state(node, argument);
    return 1;
}

static const SdkComponent components[] = {{0, rows_measure, rows_paint, rows_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = rows_hash, .component_count = 1, .components = components};

static void screen(uint32_t profile, uint32_t rows) {
    count = rows;
    asked = 0;
    side = 0;
    moved_across = 0;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, 300);
    kit_preferences(&engine, records_motion_full, profile);
    kit_catalog(&engine, rows_catalog, "https://example.org/rows.json", rows_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, (const uint32_t[]){slot_rows}, 1);
    kit_typed(&engine, slot_rows, rows_catalog, 0);
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
}

static uint32_t first(void) {
    jui_frame_enter(&engine);
    return sdk_state(kit_node_of(&engine, slot_rows));
}

static uint32_t mouse(uint32_t kind, uint32_t left, uint32_t top) {
    kit_pointer(&engine, kind, left, top);
    jui_engine_frame(&engine);
    return first();
}

static void a_drag_reaches_the_first_and_the_last_row(ctest_t *test) {
    static uint32_t passed[far_y];
    screen(records_scroll_desktop, many);
    CHECK_EQ_U64(test, mouse(records_pointer_down, bar_x, top_y), 0);
    for (uint32_t top = top_y; top < far_y; top++) {
        passed[top] = mouse(records_pointer_move, bar_x, top);
        CHECK(test, top == top_y || passed[top] >= passed[top - 1]);
    }
    CHECK_EQ_U64(test, first(), many - shown);
    for (uint32_t top = far_y - 1; top >= top_y; top--) {
        CHECK_EQ_U64(test, mouse(records_pointer_move, bar_x, top), passed[top]);
    }
    CHECK_EQ_U64(test, mouse(records_pointer_move, bar_x, 0), 0);
    CHECK_EQ_U64(test, mouse(records_pointer_up, bar_x, 0), 0);
}

static uint32_t dragged_to(uint32_t top, uint32_t step) {
    screen(records_scroll_desktop, many);
    uint32_t row = mouse(records_pointer_down, bar_x, top_y);
    for (uint32_t place = top_y; place < top;) {
        place = place + step < top ? place + step : top;
        row = mouse(records_pointer_move, bar_x, place);
    }
    return row;
}

static void a_drag_in_one_step_ends_where_one_pixel_by_pixel_does(ctest_t *test) {
    for (uint32_t top = top_y + 1; top <= far_y; top += finger_step) {
        uint32_t row = dragged_to(top, 1);
        CHECK(test, row > 0);
        CHECK_EQ_U64(test, dragged_to(top, far_y), row);
    }
}

static void a_press_on_the_track_turns_a_page(ctest_t *test) {
    screen(records_scroll_desktop, many);
    CHECK_EQ_U64(test, mouse(records_pointer_down, bar_x, track_y), page_rows);
    CHECK_EQ_U64(test, mouse(records_pointer_up, bar_x, track_y), page_rows);
    CHECK_EQ_U64(test, mouse(records_pointer_down, bar_x, track_y), 2 * page_rows);
    CHECK_EQ_U64(test, asked, 2);
}

static void the_bar_follows_the_rows(ctest_t *test) {
    screen(records_scroll_desktop, shown);
    CHECK_EQ_U64(test, jui_frame_bars(&engine.frame), 0);
    count = shown + 1;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_bars(&engine.frame), 1);
    CHECK_EQ_U64(test, jui_scroll_limit(jui_frame_bar(&engine.frame, 0)), line);
    CHECK_EQ_U64(test, mouse(records_pointer_down, bar_x, top_y), 0);
    CHECK_EQ_U64(test, mouse(records_pointer_move, bar_x, far_y), 1);
    count = many;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, first(), 1);
    CHECK_EQ_U64(test, jui_frame_bar(&engine.frame, 0)->offset, line);
}

static void the_bar_below_moves_the_places(ctest_t *test) {
    wide = true;
    screen(records_scroll_desktop, many);
    CHECK_EQ_U64(test, jui_frame_bars(&engine.frame), 2);
    CHECK_EQ_U64(test, mouse(records_pointer_down, strip_x, strip_y), 0);
    uint32_t before = 0;
    for (uint32_t left = strip_x + 1; left < strip_far; left++) {
        CHECK_EQ_U64(test, mouse(records_pointer_move, left, strip_y), 0);
        CHECK(test, side >= before);
        before = side;
    }
    CHECK_EQ_U64(test, side, text_width - room_width);
    CHECK_EQ_U64(test, mouse(records_pointer_move, 0, strip_y), 0);
    CHECK_EQ_U64(test, side, 0);
    CHECK_EQ_U64(test, mouse(records_pointer_up, 0, strip_y), 0);
    CHECK_EQ_U64(test, asked, 0);
    wide = false;
}

static void the_bar_beside_leaves_the_places(ctest_t *test) {
    wide = true;
    screen(records_scroll_desktop, many);
    CHECK_EQ_U64(test, mouse(records_pointer_down, bar_x, top_y), 0);
    CHECK(test, mouse(records_pointer_move, bar_x, track_y) > 0);
    CHECK_EQ_U64(test, moved_across, 0);
    CHECK_EQ_U64(test, engine.drag.bar_across, 0);
    (void)mouse(records_pointer_up, bar_x, track_y);
    (void)mouse(records_pointer_move, strip_x, strip_y);
    CHECK_EQ_U64(test, engine.drag.bar_across, 1);
    wide = false;
}

static uint32_t finger(uint32_t kind, uint32_t top) {
    KitPlace place = {.left = body_x, .top = top, .time = engine.clock + step_us};
    kit_touch_at(&engine, kind, place);
    jui_engine_frame(&engine);
    return first();
}

static void a_finger_keeps_what_is_left_of_a_row(ctest_t *test) {
    screen(records_scroll_android, many);
    CHECK_EQ_U64(test, finger(records_pointer_down, low_y), 0);
    for (uint32_t moved = 2 * finger_step; moved <= 20 * finger_step; moved += finger_step) {
        CHECK_EQ_U64(test, finger(records_pointer_move, low_y - moved), (moved + line / 2) / line);
    }
    for (uint32_t moved = 20 * finger_step; moved > 0; moved -= finger_step) {
        CHECK_EQ_U64(test, finger(records_pointer_move, low_y - moved), (moved + line / 2) / line);
    }
}

static void a_finger_moving_the_places_shows_the_bar(ctest_t *test) {
    wide = true;
    screen(records_scroll_android, many);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, jui_frame_bar(&engine.frame, 0), engine.clock), 0);
    for (uint32_t moved = 0; moved < body_x; moved++) {
        KitPlace place = {.left = body_x - moved, .top = low_y, .time = engine.clock + step_us};
        kit_touch_at(&engine, moved == 0 ? records_pointer_down : records_pointer_move, place);
        kit_tick(&engine, place.time);
        jui_engine_frame(&engine);
    }
    CHECK(test, side > 0);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, jui_frame_bar(&engine.frame, 0), engine.clock), jui_scroll_bar_opaque);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){.left = 1, .top = low_y, .time = engine.clock});
    kit_tick(&engine, engine.clock + jui_scroll_bar_still_us + jui_scroll_bar_fade_us);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, jui_frame_bar(&engine.frame, 0), engine.clock), 0);
    wide = false;
}

CTEST_SUITE("row_scroll",
            {"a_drag_reaches_the_first_and_the_last_row", a_drag_reaches_the_first_and_the_last_row},
            {"a_drag_in_one_step_ends_where_one_pixel_by_pixel_does", a_drag_in_one_step_ends_where_one_pixel_by_pixel_does},
            {"a_press_on_the_track_turns_a_page", a_press_on_the_track_turns_a_page},
            {"the_bar_below_moves_the_places", the_bar_below_moves_the_places},
            {"the_bar_beside_leaves_the_places", the_bar_beside_leaves_the_places},
            {"a_finger_moving_the_places_shows_the_bar", a_finger_moving_the_places_shows_the_bar},
            {"the_bar_follows_the_rows", the_bar_follows_the_rows},
            {"a_finger_keeps_what_is_left_of_a_row", a_finger_keeps_what_is_left_of_a_row})

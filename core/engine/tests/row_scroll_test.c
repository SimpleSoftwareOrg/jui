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
    width = 400,
    body_x = 50,
    low_y = line * (shown + 1) - 1,
    finger_step = 7,
    step_us = 16000
};

static JuiEngine engine;
static uint32_t count;

static SdkSize rows_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(width, line * (shown + 1)) : 0;
}

static void rows_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkRows rows = {sdk_state(node), shown, count};
    sdk_scroll_rows(node, sdk_point(sdk_left(point), sdk_top(point) + line), sdk_size(sdk_width(size), line * shown), &rows);
}

static uint32_t rows_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_rows) {
        return 0;
    }
    sdk_set_state(node, argument);
    return 1;
}

static const SdkComponent components[] = {{0, rows_measure, rows_paint, rows_event}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = rows_hash, .component_count = 1, .components = components};

static void screen(uint32_t profile, uint32_t rows) {
    count = rows;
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

CTEST_SUITE("row_scroll",
            {"a_finger_keeps_what_is_left_of_a_row", a_finger_keeps_what_is_left_of_a_row})

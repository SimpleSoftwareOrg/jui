#include "ctest/ctest.h"
#include "kit.h"

enum { row_total = 40, slot_root = row_total };
enum { kind_plain, kind_lifted, own_catalog = 1, own_hash = 0x5eed1539 };
enum { screen_width = 300, screen_height = 200, far_down = 600, step = 40, own_place = 3 };

static JuiEngine engine;

static SdkSize part_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(step, step) : 0;
}

static void plain_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
}

static void lifted_constrain(SdkNode node, SdkSize max) {
    (void)max;
    sdk_overlay(node, sdk_overlay_toast);
}

static void lifted_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_overlay_box(node, point, size, sdk_box_card);
}

static const SdkComponent components[] = {{0, part_measure, plain_paint, 0, 0}, {lifted_constrain, part_measure, lifted_paint, 0, sdk_value_lifted}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = own_hash, .component_count = 2, .components = components};

static uint32_t node_of(uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = 0;
    while (node < frame->nodes && jui_component_slot_id(&engine.tables, frame->row[node]) != slot) {
        node++;
    }
    return node < frame->nodes ? node : jui_row_none;
}

static void start(uint32_t kind) {
    uint32_t children[row_total];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_catalog(&engine, own_catalog, "own", own_hash);
    kit_viewport(&engine, screen_width, screen_height);
    for (uint32_t i = 0; i < row_total; i++) {
        kit_typed(&engine, i, own_catalog, i == own_place ? kind : kind_plain);
        children[i] = i;
    }
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, row_total);
    (void)jui_engine_register(&engine, &package);
    jui_engine_frame(&engine);
}

static void scroll(int32_t delta) {
    (void)kit_scroll(&engine, 1, screen_height - 1, delta);
    jui_engine_frame(&engine);
}

static uint32_t offset(void) {
    return engine.frame.scrolls[0].offset;
}

static void a_row_that_lifts_itself_is_always_there(ctest_t *test) {
    start(kind_lifted);
    scroll(far_down);
    CHECK(test, node_of(own_place) != jui_row_none);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    CHECK_EQ_U64(test, node_of(own_place - 1), jui_row_none);
    CHECK_EQ_U64(test, node_of(own_place + 1), jui_row_none);
}

static void any_other_row_is_not_built_there(ctest_t *test) {
    start(kind_plain);
    scroll(far_down);
    CHECK_EQ_U64(test, node_of(own_place), jui_row_none);
}

static void the_list_stands_where_it_is(ctest_t *test) {
    start(kind_lifted);
    scroll(far_down);
    CHECK_EQ_U64(test, offset(), far_down);
    uint32_t seen = node_of(row_total / 2);
    CHECK(test, seen != jui_row_none);
    SdkPoint before = seen != jui_row_none ? engine.frame.point[seen] : 0;
    for (uint32_t i = 0; i < own_place; i++) {
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, offset(), far_down);
        CHECK_EQ_U64(test, engine.frame.point[node_of(row_total / 2)], before);
    }
}

static void it_is_built_once_when_it_comes_into_view(ctest_t *test) {
    start(kind_lifted);
    scroll(far_down);
    scroll(-far_down);
    uint32_t built = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        built += jui_component_slot_id(&engine.tables, engine.frame.row[node]) == own_place ? 1 : 0;
    }
    CHECK_EQ_U64(test, built, 1);
    CHECK_EQ_U64(test, offset(), 0);
}

CTEST_SUITE("lifted_row",
            {"a_row_that_lifts_itself_is_always_there", a_row_that_lifts_itself_is_always_there},
            {"any_other_row_is_not_built_there", any_other_row_is_not_built_there},
            {"the_list_stands_where_it_is", the_list_stands_where_it_is},
            {"it_is_built_once_when_it_comes_into_view", it_is_built_once_when_it_comes_into_view})

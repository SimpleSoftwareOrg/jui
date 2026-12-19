#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_chart,
    slot_pages,
    slot_one,
    slot_two,
    chart_catalog = 1,
    pages_width = 200,
    pages_height = 100,
    chart_hash = 0x1234abcd,
    chart_width = 120,
    chart_height = 40
};

static JuiEngine engine;
static uint32_t painted;

static SdkSize chart_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(chart_width, chart_height) : 0;
}

static void chart_paint(SdkNode node, SdkPoint point, SdkSize size) {
    painted += node != sdk_node_none ? 1 : 0;
    sdk_rect(point, size, sdk_box_card);
}

static uint32_t constrained;
static uint32_t events;

static void pages_constrain(SdkNode node, SdkSize max) {
    constrained += max > 0 ? 1 : 0;
    sdk_hide(sdk_child(node, 1));
}

static SdkSize pages_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(pages_width, pages_height) : 0;
}

static void pages_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, sdk_child_size(sdk_child(node, 0)));
    sdk_place(sdk_child(node, 1), point, sdk_child_size(sdk_child(node, 1)));
    sdk_focus(node, point, size);
}

static uint32_t pages_event(SdkNode node, uint32_t kind, uint32_t argument) {
    events += node != sdk_node_none && kind == sdk_event_press ? 1 + 0 * argument : 0;
    return 1;
}

static const SdkComponent chart_components[] = {{0, chart_measure, chart_paint, 0}, {pages_constrain, pages_measure, pages_paint, pages_event}};
static const SdkPackage chart = {sdk_abi_hash, chart_hash, 2, chart_components};
static const SdkPackage wrong_abi = {sdk_abi_hash + 1, chart_hash, 1, chart_components};
static const SdkPackage wrong_catalog = {sdk_abi_hash, chart_hash + 1, 1, chart_components};
static const SdkPackage empty = {sdk_abi_hash, chart_hash, 0, chart_components};
static const char chart_id[] = "https://example.org/chart.json";

static void screen(void) {
    static const uint32_t root[] = {slot_chart};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, chart_catalog, chart_id, chart_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_chart, chart_catalog, 0);
    painted = 0;
}

static void a_named_catalog_is_requested_once(ctest_t *test) {
    screen();
    JuiBytes name = {0, 0};
    CHECK_EQ_U64(test, jui_engine_wanted_catalog(&engine, &name), chart_catalog);
    CHECK(test, kit_text_is(name, chart_id));
    CHECK_EQ_U64(test, jui_engine_wanted_catalog(&engine, &name), RECORDS_NONE);
}

static void unloaded_components_draw_placeholders(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, painted, 0);
    CHECK(test, engine.frame.draw_count > 0);
}

static void wrong_packages_are_refused(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, 0), jui_package_bounds);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &wrong_abi), jui_package_abi);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &wrong_catalog), jui_package_catalog);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &empty), jui_package_shape);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, painted, 0);
}

static void a_registered_package_measures_and_paints(ctest_t *test) {
    screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    CHECK(test, engine.packages[chart_catalog] == &chart);
    CHECK(test, engine.packages[0] == 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, painted, 1);
}

static bool drawn(const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && kit_text_is(jui_engine_draw_text(&engine, draw), text)) {
            return true;
        }
    }
    return false;
}

static void packages_constrain_hide_and_take_events(ctest_t *test) {
    static const uint32_t root[] = {slot_pages};
    static const uint32_t pages[] = {slot_one, slot_two};
    screen();
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_pages, chart_catalog, 1);
    kit_children(&engine, slot_pages, pages, 2);
    kit_component(&engine, slot_one, "one", "Text");
    kit_text(&engine, slot_one, "text", "One");
    kit_component(&engine, slot_two, "two", "Text");
    kit_text(&engine, slot_two, "text", "Two");
    CHECK_EQ_U64(test, jui_engine_register(&engine, &chart), jui_package_ok);
    constrained = 0;
    events = 0;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, constrained, 1);
    CHECK(test, drawn("One"));
    CHECK(test, !drawn("Two"));
    CHECK_EQ_U64(test, engine.frame.size[kit_node_of(&engine, slot_two)], 0);
    kit_click(&engine, 10, 10);
    CHECK_EQ_U64(test, events, 1);
}

CTEST_SUITE("packages",
            { "packages_constrain_hide_and_take_events", packages_constrain_hide_and_take_events },
            { "a_named_catalog_is_requested_once", a_named_catalog_is_requested_once },
            { "unloaded_components_draw_placeholders", unloaded_components_draw_placeholders },
            { "wrong_packages_are_refused", wrong_packages_are_refused },
            { "a_registered_package_measures_and_paints", a_registered_package_measures_and_paints })

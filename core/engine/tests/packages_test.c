#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_chart,
    chart_catalog = 1,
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

static const SdkComponent chart_components[] = {{0, chart_measure, chart_paint, 0}};
static const SdkPackage chart = {sdk_abi_hash, chart_hash, 1, chart_components};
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

CTEST_SUITE("packages",
            { "a_named_catalog_is_requested_once", a_named_catalog_is_requested_once },
            { "unloaded_components_draw_placeholders", unloaded_components_draw_placeholders },
            { "wrong_packages_are_refused", wrong_packages_are_refused },
            { "a_registered_package_measures_and_paints", a_registered_package_measures_and_paints })

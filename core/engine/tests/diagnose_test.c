#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_odd,
    slot_card,
    slot_label,
    slot_packaged,
    catalog_slot = 1,
    sample_hash = 0x5a17e,
    sample_height = 40,
    width = 400,
    height = 600
};

static JuiEngine engine;

static uint32_t errors_with(uint32_t code, uint32_t component) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    uint32_t offset = 0;
    while (offset < outbox.length && records_check(outbox.bytes + offset, outbox.length - offset) > 0) {
        const RecordsError *error = (const void *)(outbox.bytes + offset);
        bool wanted = error->header.kind == records_kind_error && error->code == code;
        found += wanted && error->component == component && error->surface == kit_surface ? 1 : 0;
        offset += error->header.length;
    }
    return found;
}

static void screen(const uint32_t *children, uint32_t count) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, count);
}

static void unknown_type_is_reported_once(ctest_t *test) {
    static const uint32_t children[] = {slot_odd};
    screen(children, 1);
    kit_component(&engine, slot_odd, "odd", "Gizmo");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_odd), 1);
    CHECK(test, jui_frame_hidden(&engine.frame, 1));
    CHECK_EQ_U64(test, engine.frame.draw_count, 0);
    kit_text(&engine, slot_odd, "text", "again");
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_odd), 1);
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void redefinition_reports_again(ctest_t *test) {
    static const uint32_t children[] = {slot_odd};
    screen(children, 1);
    kit_component(&engine, slot_odd, "odd", "Gizmo");
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
    kit_component(&engine, slot_odd, "odd", "Text");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    kit_component(&engine, slot_odd, "odd", "Widget");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_odd), 1);
}

static SdkSize sample_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(width, sample_height) : 0;
}

static void sample_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, node != sdk_node_none ? sdk_box_card : sdk_box_placeholder);
}

static const SdkComponent sample_components[] = {{0, sample_measure, sample_paint, 0, 0}};
static const SdkPackage sample = {.abi_hash = sdk_abi_hash, .catalog_hash = sample_hash, .component_count = 1, .components = sample_components};

static void packaged_screen(void) {
    static const uint32_t children[] = {slot_packaged, slot_label};
    screen(children, 2);
    kit_catalog(&engine, catalog_slot, "https://example.org/catalog.json", sample_hash);
    kit_typed(&engine, slot_packaged, catalog_slot, RECORDS_NONE);
    kit_typed(&engine, slot_label, catalog_slot, 0);
    jui_engine_frame(&engine);
}

static void loading_package_is_not_an_unknown_type(ctest_t *test) {
    packaged_screen();
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void unknown_packaged_type_is_reported(ctest_t *test) {
    packaged_screen();
    CHECK_EQ_U64(test, jui_engine_register(&engine, &sample), jui_package_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_packaged), 1);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_label), 0);
}

static bool announced(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return true;
        }
    }
    return false;
}

static void an_unknown_type_takes_no_layout_space(ctest_t *test) {
    static const uint32_t children[] = {slot_odd, slot_label};
    screen(children, 2);
    kit_component(&engine, slot_odd, "odd", "Gizmo");
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "after");
    kit_number(&engine, slot_odd, "weight", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[1]), 0);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[2]), sdk_top(engine.frame.point[0]));
    CHECK(test, !announced(1));
}

static void a_loading_box_goes_when_the_package_has_no_such_type(ctest_t *test) {
    packaged_screen();
    CHECK(test, !jui_frame_hidden(&engine.frame, 1));
    CHECK(test, sdk_height(engine.frame.size[1]) > 0);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &sample), jui_package_ok);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, 1));
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[1]), 0);
    CHECK(test, !announced(1));
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[2]), sdk_top(engine.frame.point[0]));
}

static void cycle_is_cut_and_reported_once(ctest_t *test) {
    static const uint32_t children[] = {slot_card};
    screen(children, 1);
    kit_component(&engine, slot_card, "card", "Card");
    kit_child_at(&engine, slot_card, "child", slot_root);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, 3);
    CHECK_EQ_U64(test, engine.frame.row[2], jui_component_row(&engine.tables, slot_root));
    CHECK(test, jui_frame_hidden(&engine.frame, 2));
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[2]), 0);
    CHECK_EQ_U64(test, engine.frame.count[2], 0);
    CHECK_EQ_U64(test, errors_with(records_code_cyclic_reference, slot_root), 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, errors_with(records_code_cyclic_reference, slot_root), 1);
}

static void conformance_screen_reports_both(ctest_t *test) {
    static const uint32_t children[] = {slot_odd, slot_card};
    screen(children, 2);
    kit_component(&engine, slot_odd, "unknown_widget", "UnregisteredFutureWidget");
    kit_component(&engine, slot_card, "cycle_card", "Card");
    kit_child_at(&engine, slot_card, "child", slot_root);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, 4);
    CHECK_EQ_U64(test, errors_with(records_code_unknown_component_type, slot_odd), 1);
    CHECK_EQ_U64(test, errors_with(records_code_cyclic_reference, slot_root), 1);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

CTEST_SUITE("diagnose",
            { "unknown_type_is_reported_once", unknown_type_is_reported_once },
            { "redefinition_reports_again", redefinition_reports_again },
            { "loading_package_is_not_an_unknown_type", loading_package_is_not_an_unknown_type },
            { "unknown_packaged_type_is_reported", unknown_packaged_type_is_reported },
            { "an_unknown_type_takes_no_layout_space", an_unknown_type_takes_no_layout_space },
            { "a_loading_box_goes_when_the_package_has_no_such_type", a_loading_box_goes_when_the_package_has_no_such_type },
            { "cycle_is_cut_and_reported_once", cycle_is_cut_and_reported_once },
            { "conformance_screen_reports_both", conformance_screen_reports_both })

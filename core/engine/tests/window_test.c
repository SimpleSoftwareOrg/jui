#include <stdio.h>
#include <string.h>

#include "core/frame/window.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    total_rows = 100000,
    far_row = 99000,
    window_rows = 20
};

static JuiEngine engine;
static char path[48];
static const char range_name[] = "jui.visibleRange";

static void rows_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_data_length(&engine, "/rows", total_rows);
}

static void send_window(uint32_t first, uint32_t count) {
    kit_data_length(&engine, "/rows", total_rows);
    for (uint32_t i = first; i < first + count; i++) {
        snprintf(path, sizeof path, "/rows/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
}

static uint32_t ranges_sent(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    for (uint32_t i = 0; i + sizeof range_name - 1 <= outbox.length; i++) {
        found += memcmp(outbox.bytes + i, range_name, sizeof range_name - 1) == 0 ? 1 : 0;
    }
    return found;
}

static bool find_text(const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && kit_text_is(jui_engine_draw_text(&engine, draw), text)) {
            return true;
        }
    }
    return false;
}

static uint32_t first_item(void) {
    uint32_t list = kit_node_of(&engine, slot_root);
    return engine.frame.index[engine.frame.first[list]];
}

static void scroll_to(uint32_t row) {
    uint32_t list = jui_component_row(&engine.tables, slot_root);
    uint32_t item = jui_component_row(&engine.tables, slot_item);
    jui_component_set_state(&engine.tables, list, row * jui_component_extent(&engine.tables, item));
}

static void declared_array_has_its_length(ctest_t *test) {
    rows_screen();
    JuiBytes rows = {(const uint8_t *)"/rows", 5};
    uint32_t array = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), rows);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, array), total_rows);
    CHECK_EQ_U64(test, jui_data_declared(&engine.data, array), total_rows);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/rows/99999/name", "Last"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/rows/100000/name", "Past"), jui_apply_data);
    kit_data_container(&engine, "/plain", records_value_array);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/plain/10001", "Past"), jui_apply_data);
}

static void holes_in_view_ask_for_the_range(ctest_t *test) {
    rows_screen();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    CHECK_EQ_U64(test, jui_engine_action_digest(&engine, 0), engine.frame.digest);
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 0);
    send_window(0, window_rows);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 0);
}

static void far_window_keeps_memory_flat(ctest_t *test) {
    rows_screen();
    send_window(0, window_rows);
    jui_engine_frame(&engine);
    uint32_t nodes = jui_data_nodes_used(&engine.data);
    jui_engine_outbox_clear(&engine);
    scroll_to(far_row);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, first_item(), far_row);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    send_window(far_row, window_rows);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, first_item(), far_row);
    CHECK_EQ_U64(test, jui_data_nodes_used(&engine.data), nodes);
    CHECK(test, engine.frame.nodes <= jui_list_window + 1);
    CHECK(test, find_text("Row"));
}

static void nested_children_carry_their_item(ctest_t *test) {
    static const uint32_t cells[] = {slot_item + 1};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Row");
    kit_children(&engine, slot_item, cells, 1);
    kit_component(&engine, slot_item + 1, "cell", "Text");
    kit_bound(&engine, slot_item + 1, "text", "name");
    send_window(0, 3);
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_root);
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t row = engine.frame.first[list] + i;
        CHECK_EQ_U64(test, engine.frame.index[engine.frame.first[row]], i);
    }
}

static void scratch_screen(const SdkPackage *package) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Text");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    sdk_scratch_clear();
    (void)sdk_scratch_put('x');
    engine.packages[0] = package;
    engine.call_package = package;
}

static void engine_init_clears_package_window(ctest_t *test) {
    static const SdkPackage package = {0};
    uint8_t buffer[16];
    SdkTextSpan span = {buffer, sizeof buffer, 0};
    scratch_screen(&package);
    uint32_t node = kit_node_of(&engine, slot_root);
    jui_frame_package_window(&engine, &package, (uintptr_t)&span, (uintptr_t)&span + sizeof span);
    CHECK_EQ_U64(test, sdk_text_copy(node, sdk_ref_scratch, &span), 0);
    scratch_screen(&package);
    node = kit_node_of(&engine, slot_root);
    CHECK_EQ_U64(test, sdk_text_copy(node, sdk_ref_scratch, &span), 1);
    jui_frame_package_windows_clear();
}

CTEST_SUITE("window",
           { "engine_init_clears_package_window", engine_init_clears_package_window },
           { "nested_children_carry_their_item", nested_children_carry_their_item },
           { "declared_array_has_its_length", declared_array_has_its_length },
           { "holes_in_view_ask_for_the_range", holes_in_view_ask_for_the_range },
           { "far_window_keeps_memory_flat", far_window_keeps_memory_flat })

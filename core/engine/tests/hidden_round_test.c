#include "core/frame/window.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_switcher,
    slot_list,
    slot_box,
    slot_item,
    slot_detail,
    slot_unknown_in_list,
    slot_unknown_direct,
    slot_menu,
    slot_anchor,
    slot_menu_item,
    custom_catalog = 1,
    custom_hash = 0x5eed2019,
    view_width = 300,
    view_height = 200,
    wide_min = 300,
    detail_tall = 400,
    detail_short = 40,
    item_height = 24,
    unknown_type = 99,
    kind_switcher = 0,
    kind_detail = 1,
    kind_menu = 2
};

static JuiEngine engine;

static bool is_unmounted(uint32_t node) {
    return (engine.frame.unmounted[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

static bool has_a11y(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return true;
        }
    }
    return false;
}

static void switcher_constrain(SdkNode node, SdkSize max) {
    bool wide = sdk_width(max) >= wide_min;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (i == 0 && !wide) {
            sdk_hide(child);
        } else {
            sdk_constrain(child, max);
        }
    }
}

static SdkSize switcher_measure(SdkNode node, SdkSize max) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t own = sdk_height(sdk_child_size(sdk_child(node, i)));
        height = own > height ? own : height;
    }
    return sdk_size(sdk_width(max), height);
}

static void switcher_paint(SdkNode node, SdkPoint point, SdkSize size) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (i != 0 || sdk_width(size) >= wide_min) {
            sdk_place(child, point, size);
        }
    }
}

static SdkSize detail_measure(SdkNode node, SdkSize max) {
    uint32_t height = sdk_number(node, 0) != 0 ? detail_tall : detail_short;
    return sdk_size(sdk_width(max), height);
}

static void detail_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

static void menu_constrain(SdkNode node, SdkSize max) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i == 0) {
            sdk_constrain(sdk_child(node, i), max);
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

static SdkSize menu_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_size(sdk_child(node, 0));
}

static void menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
}

static const SdkComponent components[] = {
    [kind_switcher] = {switcher_constrain, switcher_measure, switcher_paint, 0, 0},
    [kind_detail] = {0, detail_measure, detail_paint, 0, 0},
    [kind_menu] = {menu_constrain, menu_measure, menu_paint, 0, sdk_value_scrolls_rest},
};

static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = custom_hash, .component_count = 3, .components = components};

static void setup_base(void) {
    static const uint32_t root[] = {slot_switcher};
    static const uint32_t box[] = {slot_item};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_catalog(&engine, custom_catalog, "https://example.org/hidden.json", custom_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_switcher, custom_catalog, kind_switcher);
    kit_component(&engine, slot_list, "list", "Column");
    kit_component(&engine, slot_box, "box", "Column");
    kit_children(&engine, slot_box, box, 1);
    kit_component(&engine, slot_item, "item", "Text");
    kit_text(&engine, slot_item, "text", "Entry");
    kit_typed(&engine, slot_detail, custom_catalog, kind_detail);
    kit_slot_bound(&engine, slot_detail, 0, "/tall");
    (void)jui_engine_register(&engine, &package);
}

static void a_hidden_child_comes_back_with_its_subtree(ctest_t *test) {
    static const uint32_t panes[] = {slot_list, slot_detail};
    static const uint32_t items[] = {slot_box};
    setup_base();
    kit_children(&engine, slot_switcher, panes, 2);
    kit_children(&engine, slot_list, items, 1);
    kit_data_number(&engine, "/tall", 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_list)));
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_box)));
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_item)));
    CHECK(test, !has_a11y(kit_node_of(&engine, slot_item)));
    kit_data_number(&engine, "/tall", 0);
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_list)));
    CHECK(test, !jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_box)));
    CHECK(test, !jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_item)));
    CHECK(test, sdk_width(engine.frame.size[kit_node_of(&engine, slot_item)]) == view_width);
    CHECK(test, has_a11y(kit_node_of(&engine, slot_item)));
}

static void a_child_hidden_without_unmounted_stays_hidden(ctest_t *test) {
    static const uint32_t panes[] = {slot_list, slot_detail, slot_unknown_direct};
    static const uint32_t items[] = {slot_box, slot_unknown_in_list};
    setup_base();
    kit_typed(&engine, slot_unknown_in_list, custom_catalog, unknown_type);
    kit_typed(&engine, slot_unknown_direct, custom_catalog, unknown_type);
    kit_children(&engine, slot_switcher, panes, 3);
    kit_children(&engine, slot_list, items, 2);
    kit_data_number(&engine, "/tall", 1);
    jui_engine_frame(&engine);
    kit_data_number(&engine, "/tall", 0);
    jui_engine_frame(&engine);
    uint32_t in_list = kit_node_of(&engine, slot_unknown_in_list);
    uint32_t direct = kit_node_of(&engine, slot_unknown_direct);
    CHECK(test, !jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_item)));
    CHECK(test, jui_frame_hidden(&engine.frame, in_list) && !is_unmounted(in_list));
    CHECK(test, jui_frame_hidden(&engine.frame, direct) && !is_unmounted(direct));
    kit_data_number(&engine, "/tall", 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, in_list) && !is_unmounted(in_list));
    CHECK(test, jui_frame_hidden(&engine.frame, direct) && !is_unmounted(direct));
}

static void a_closed_pane_component_stays_hidden_across_rounds(ctest_t *test) {
    static const uint32_t panes[] = {slot_list, slot_detail, slot_menu};
    static const uint32_t items[] = {slot_box};
    static const uint32_t menu_kids[] = {slot_anchor, slot_menu_item};
    setup_base();
    kit_component(&engine, slot_anchor, "anchor", "Text");
    kit_text(&engine, slot_anchor, "text", "Menu");
    kit_component(&engine, slot_menu_item, "menu_item", "Text");
    kit_text(&engine, slot_menu_item, "text", "Hidden item");
    kit_typed(&engine, slot_menu, custom_catalog, kind_menu);
    kit_children(&engine, slot_menu, menu_kids, 2);
    kit_children(&engine, slot_switcher, panes, 3);
    kit_children(&engine, slot_list, items, 1);
    kit_data_number(&engine, "/tall", 1);
    jui_engine_frame(&engine);
    kit_data_number(&engine, "/tall", 0);
    jui_engine_frame(&engine);
    uint32_t hidden_item = kit_node_of(&engine, slot_menu_item);
    CHECK(test, !jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_item)));
    CHECK(test, jui_frame_hidden(&engine.frame, hidden_item) && is_unmounted(hidden_item));
    CHECK(test, !has_a11y(hidden_item));
}

static void a_child_hides_again_when_narrowed(ctest_t *test) {
    static const uint32_t panes[] = {slot_list, slot_detail};
    static const uint32_t items[] = {slot_box};
    setup_base();
    kit_children(&engine, slot_switcher, panes, 2);
    kit_children(&engine, slot_list, items, 1);
    kit_data_number(&engine, "/tall", 0);
    jui_engine_frame(&engine);
    CHECK(test, has_a11y(kit_node_of(&engine, slot_item)));
    kit_data_number(&engine, "/tall", 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_list)));
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_box)));
    CHECK(test, jui_frame_hidden(&engine.frame, kit_node_of(&engine, slot_item)));
    CHECK(test, !has_a11y(kit_node_of(&engine, slot_item)));
    CHECK(test, engine.frame.size[kit_node_of(&engine, slot_list)] == 0);
}

CTEST_SUITE("hidden_round",
            { "a_hidden_child_comes_back_with_its_subtree", a_hidden_child_comes_back_with_its_subtree },
            { "a_child_hidden_without_unmounted_stays_hidden", a_child_hidden_without_unmounted_stays_hidden },
            { "a_closed_pane_component_stays_hidden_across_rounds", a_closed_pane_component_stays_hidden_across_rounds },
            { "a_child_hides_again_when_narrowed", a_child_hides_again_when_narrowed })

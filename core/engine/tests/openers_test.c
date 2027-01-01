#include "core/engine/engine.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_one, slot_menu, slot_anchor, slot_first, slot_last, slot_second };
enum {
    view_width = 300,
    view_height = 600,
    second = 1,
    menu_catalog = 1,
    menu_hash = 0x51a7e,
    menu_kind = 0,
    field_kind = 1,
    picker_kind = 2,
    scoped_kind = 3,
    menu_item_height = 40,
    menu_width = 160,
    key_tab = records_key_named_base + 3
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static const char *const menu_texts[] = {"/menu", "/note"};

static void menu_constrain(SdkNode node, SdkSize max) {
    if (sdk_number(node, sdk_model(0)) == 0 || max == 0) {
        for (uint32_t i = 1; i < sdk_child_count(node); i++) {
            sdk_hide(sdk_child(node, i));
        }
        return;
    }
    sdk_overlay_children(node, sdk_overlay_anchored);
    sdk_focus_scope(sdk_child(node, 1), 0);
}

static SdkSize menu_measure(SdkNode node, SdkSize max) {
    return max > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
    sdk_place(sdk_child(node, 1), sdk_point(0, menu_item_height * 2), sdk_child_size(sdk_child(node, 1)));
    sdk_overlay_box(node, sdk_point(0, menu_item_height * 2), sdk_size(menu_width, menu_item_height), sdk_box_card);
}

static uint32_t menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)argument;
    if (kind == sdk_event_dismiss) {
        sdk_write_flag(node, sdk_model(0), 0);
        return 1;
    }
    return 0;
}

static bool field_hidden;
static uint32_t trap_row = jui_row_none;

static void field_constrain(SdkNode node, SdkSize max) {
    if (field_hidden) {
        sdk_hide(node);
        return;
    }
    if (trap_row != jui_row_none && engine.frame.row[node] == trap_row) {
        sdk_focus_scope(node, 1);
        return;
    }
    if (sdk_number(node, sdk_model(0)) == 0 || max == 0) {
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            sdk_hide(sdk_child(node, i));
        }
        return;
    }
    sdk_overlay_children(node, sdk_overlay_anchored);
}

static SdkSize field_measure(SdkNode node, SdkSize max) {
    (void)node;
    return max > 0 ? sdk_size(menu_width, menu_item_height) : 0;
}

static void field_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    uint32_t top = sdk_top(point) + sdk_height(size);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        sdk_place(child, sdk_point(sdk_left(point), top), sdk_child_size(child));
        top += sdk_height(sdk_child_size(child));
    }
    if (sdk_child_count(node) > 0) {
        SdkPoint box = sdk_point(sdk_left(point), sdk_top(point) + sdk_height(size));
        sdk_overlay_box(node, box, sdk_size(menu_width, top - sdk_top(point) - sdk_height(size)), sdk_box_card);
    }
}

static void picker_constrain(SdkNode node, SdkSize max) {
    if (sdk_number(node, sdk_model(0)) == 0 || max == 0) {
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            sdk_hide(sdk_child(node, i));
        }
        return;
    }
    sdk_overlay_children(node, sdk_overlay_anchored);
}

static SdkSize picker_measure(SdkNode node, SdkSize max) {
    (void)node;
    return max > 0 ? sdk_size(menu_width, menu_item_height) : 0;
}

static void picker_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    bool within = sdk_focused(node) != 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        within = within || sdk_focused(option) != 0;
        sdk_place(option, sdk_point(0, menu_item_height * (i + 2)), sdk_child_size(option));
    }
    if (!within && sdk_state(node) != 0) {
        sdk_set_state(node, 0);
        sdk_write_flag(node, sdk_model(0), 0);
    } else if (within) {
        sdk_set_state(node, 1);
    }
    sdk_overlay_box(node, sdk_point(0, menu_item_height * 2), sdk_size(menu_width, menu_item_height * sdk_child_count(node)), sdk_box_card);
}

static void scoped_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    menu_paint(node, point, size);
}

static const SdkComponent menu_components[] = {
    [menu_kind] = {menu_constrain, menu_measure, menu_paint, menu_event, sdk_value_scrolls_rest},
    [field_kind] = {field_constrain, field_measure, field_paint, 0, sdk_value_scrolls_all},
    [picker_kind] = {picker_constrain, picker_measure, picker_paint, menu_event, sdk_value_scrolls_all},
    [scoped_kind] = {menu_constrain, menu_measure, scoped_paint, menu_event, sdk_value_scrolls_rest},
};

static const SdkPackage menu_package = {
    .abi_hash = sdk_abi_hash,
    .catalog_hash = menu_hash,
    .component_count = 4,
    .components = menu_components,
    .text_count = 2,
    .texts = menu_texts,
};

static void menu_button(uint32_t slot, const char *identifier) {
    kit_component(&engine, slot, identifier, "Button");
    kit_action(&engine, slot, identifier, "/note");
}

static void menu_screen(void) {
    static const uint32_t root[] = {slot_one, slot_menu, slot_last};
    static const uint32_t menu[] = {slot_anchor, slot_first};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, menu_catalog, "https://example.org/menu.json", menu_hash);
    (void)jui_engine_register(&engine, &menu_package);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 3);
    menu_button(slot_one, "one");
    kit_typed(&engine, slot_menu, menu_catalog, menu_kind);
    kit_children(&engine, slot_menu, menu, 2);
    menu_button(slot_anchor, "anchor");
    menu_button(slot_first, "first");
    menu_button(slot_last, "last");
    kit_data_flag(&engine, "/menu", 1);
    jui_engine_frame(&engine);
}

static void focus_slot(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    engine.focus.row = engine.frame.row[node];
    engine.focus.item = engine.frame.item[node];
    engine.focus.keyboard = jui_focus_pointed;
    jui_engine_frame(&engine);
}

static void an_opened_menu_leaves_past_its_anchor(ctest_t *test) {
    menu_screen();
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    CHECK_EQ_U64(test, engine.frame.scope_mark_count, 1);
    CHECK_EQ_U64(test, engine.scope_count, 1);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_first)]);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_last)]);
    menu_screen();
    kit_key(&engine, key_tab, 0);
    kit_key(&engine, key_tab, records_modifier_shift);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_one)]);
}

static void an_opened_menu_returns_to_prior_focus(ctest_t *test) {
    menu_screen();
    kit_data_flag(&engine, "/menu", 0);
    jui_engine_frame(&engine);
    focus_slot(slot_one);
    kit_data_flag(&engine, "/menu", 1);
    jui_engine_frame(&engine);
    kit_key(&engine, key_tab, 0);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_anchor)]);
}

static void field_button(JuiEngine *target, uint32_t slot, const char *name) {
    kit_component(target, slot, name, "Button");
    kit_action(target, slot, name, "/note");
}

static void field_start(JuiEngine *target, bool swapped) {
    static const uint32_t root[] = {slot_one, slot_menu, slot_last};
    static const uint32_t other[] = {slot_one, slot_last, slot_menu};
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, view_width, view_height);
    kit_catalog(target, menu_catalog, "https://example.org/menu.json", menu_hash);
    (void)jui_engine_register(target, &menu_package);
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, swapped ? other : root, 3);
    field_button(target, slot_one, "one");
}

static void field_screen(JuiEngine *target, bool swapped) {
    static const uint32_t options[] = {slot_first};
    field_start(target, swapped);
    if (swapped) {
        field_button(target, slot_last, "last");
    }
    kit_typed(target, slot_menu, menu_catalog, field_kind);
    kit_children(target, slot_menu, options, 1);
    field_button(target, slot_first, "first");
    if (!swapped) {
        field_button(target, slot_last, "last");
    }
    kit_data_flag(target, "/menu", 1);
    jui_engine_frame(target);
}

static void a_gone_lifted_child_returns_focus_to_its_target(ctest_t *test) {
    field_screen(&engine, false);
    focus_slot(slot_first);
    CHECK_EQ_U64(test, engine.focus.within_row, engine.frame.row[kit_node_of(&engine, slot_menu)]);
    CHECK_EQ_U64(test, engine.focus.within_item, engine.frame.item[kit_node_of(&engine, slot_menu)]);
    engine.focus.caret = 0;
    engine.focus.anchor = 0;
    kit_children(&engine, slot_menu, 0, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_menu)]);
    CHECK_EQ_U64(test, engine.focus.item, engine.frame.item[kit_node_of(&engine, slot_menu)]);
    CHECK_EQ_U64(test, engine.focus.caret, UINT32_MAX);
    CHECK_EQ_U64(test, engine.focus.anchor, UINT32_MAX);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.within_row, jui_row_none);
    CHECK_EQ_U64(test, engine.focus.within_item, jui_row_none);
    field_screen(&engine, false);
    focus_slot(slot_first);
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, engine.focus.within_row, jui_row_none);
    CHECK_EQ_U64(test, engine.focus.within_item, jui_row_none);
}

static void a_gone_lifted_child_clears_when_parent_refuses(ctest_t *test) {
    static const uint32_t without_menu[] = {slot_one, slot_last};
    static const uint32_t anchor_only[] = {slot_anchor};
    menu_screen();
    focus_slot(slot_first);
    kit_children(&engine, slot_menu, anchor_only, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    field_screen(&engine, false);
    focus_slot(slot_first);
    kit_children(&engine, slot_root, without_menu, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    field_screen(&engine, false);
    kit_typed(&engine, slot_last, menu_catalog, field_kind);
    trap_row = jui_component_row(&engine.tables, slot_last);
    jui_engine_frame(&engine);
    focus_slot(slot_first);
    kit_children(&engine, slot_menu, 0, 0);
    jui_engine_frame(&engine);
    trap_row = jui_row_none;
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
}

static void a_gone_lifted_child_checks_hidden_and_item(ctest_t *test) {
    field_screen(&engine, false);
    focus_slot(slot_first);
    kit_children(&engine, slot_menu, 0, 0);
    field_hidden = true;
    jui_engine_frame(&engine);
    field_hidden = false;
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    field_screen(&engine, false);
    uint32_t first = kit_node_of(&engine, slot_first);
    engine.focus.row = engine.frame.row[first];
    engine.focus.item = engine.frame.item[first];
    engine.focus.within_row = engine.frame.row[kit_node_of(&engine, slot_menu)];
    engine.focus.within_item = second;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.within_item, jui_row_none);
}

static void a_gone_lifted_child_survives_a_snapshot(ctest_t *test) {
    field_screen(&engine, false);
    field_screen(&twin, true);
    CHECK(test, jui_component_row(&engine.tables, slot_menu) != jui_component_row(&twin.tables, slot_menu));
    focus_slot(slot_first);
    jui_replay_init(&replay, 1);
    CHECK(test, jui_snapshot_write(&engine, &replay));
    uint32_t length = jui_replay_export(&replay, log_bytes, sizeof log_bytes);
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    bool found = false;
    while (jui_replay_next((JuiBytes){log_bytes, length}, &offset, &entry)) {
        if (entry.kind == jui_replay_state) {
            CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_ok);
            found = true;
        }
    }
    CHECK(test, found);
    CHECK_EQ_U64(test, twin.focus.within_row, jui_component_row(&twin.tables, slot_menu));
    CHECK_EQ_U64(test, twin.focus.within_item, engine.focus.within_item);
    kit_children(&twin, slot_menu, 0, 0);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.focus.row, twin.frame.row[kit_node_of(&twin, slot_menu)]);
    CHECK_EQ_U64(test, twin.focus.caret, UINT32_MAX);
    CHECK_EQ_U64(test, twin.focus.anchor, UINT32_MAX);
}

static void picker_screen(uint32_t kind) {
    static const uint32_t root[] = {slot_one, slot_menu, slot_last};
    static const uint32_t options[] = {slot_first, slot_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, menu_catalog, "https://example.org/menu.json", menu_hash);
    (void)jui_engine_register(&engine, &menu_package);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 3);
    menu_button(slot_one, "one");
    kit_typed(&engine, slot_menu, menu_catalog, kind);
    kit_children(&engine, slot_menu, options, 2);
    if (kind == scoped_kind) {
        kit_component(&engine, slot_first, "first", "Text");
        kit_text(&engine, slot_first, "text", "More");
    } else {
        menu_button(slot_first, "first");
    }
    menu_button(slot_second, "second");
    menu_button(slot_last, "last");
    kit_data_flag(&engine, "/menu", 1);
    jui_engine_frame(&engine);
}

static void tab_leaves_lifted_children_in_one_press(ctest_t *test) {
    picker_screen(picker_kind);
    focus_slot(slot_first);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_last)]);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
    picker_screen(picker_kind);
    focus_slot(slot_first);
    kit_key(&engine, key_tab, records_modifier_shift);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_one)]);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

static void a_scoped_menu_target_still_leaves_on_tab(ctest_t *test) {
    picker_screen(scoped_kind);
    focus_slot(slot_second);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_last)]);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
    picker_screen(scoped_kind);
    focus_slot(slot_second);
    kit_key(&engine, key_tab, records_modifier_shift);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_one)]);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

static void tab_walks_on_when_it_came_by_tab(ctest_t *test) {
    picker_screen(picker_kind);
    focus_slot(slot_last);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_first)]);
    CHECK(test, engine.focus.by_tab);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_second)]);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_one)]);
}

static void tab_wraps_past_lifted_options(ctest_t *test) {
    static const uint32_t root[] = {slot_menu, slot_last};
    static const uint32_t options[] = {slot_first, slot_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_catalog(&engine, menu_catalog, "https://example.org/menu.json", menu_hash);
    (void)jui_engine_register(&engine, &menu_package);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 2);
    kit_typed(&engine, slot_menu, menu_catalog, picker_kind);
    kit_children(&engine, slot_menu, options, 2);
    menu_button(slot_first, "first");
    menu_button(slot_second, "second");
    menu_button(slot_last, "last");
    kit_data_flag(&engine, "/menu", 1);
    jui_engine_frame(&engine);
    focus_slot(slot_first);
    kit_key(&engine, key_tab, records_modifier_shift);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_last)]);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

CTEST_SUITE("openers",
            {"an_opened_menu_leaves_past_its_anchor", an_opened_menu_leaves_past_its_anchor},
            {"an_opened_menu_returns_to_prior_focus", an_opened_menu_returns_to_prior_focus},
            {"a_gone_lifted_child_returns_focus_to_its_target", a_gone_lifted_child_returns_focus_to_its_target},
            {"a_gone_lifted_child_clears_when_parent_refuses", a_gone_lifted_child_clears_when_parent_refuses},
            {"a_gone_lifted_child_checks_hidden_and_item", a_gone_lifted_child_checks_hidden_and_item},
            {"a_gone_lifted_child_survives_a_snapshot", a_gone_lifted_child_survives_a_snapshot},
            {"tab_leaves_lifted_children_in_one_press", tab_leaves_lifted_children_in_one_press},
            {"a_scoped_menu_target_still_leaves_on_tab", a_scoped_menu_target_still_leaves_on_tab},
            {"tab_walks_on_when_it_came_by_tab", tab_walks_on_when_it_came_by_tab},
            {"tab_wraps_past_lifted_options", tab_wraps_past_lifted_options})

#include <stdio.h>

#include "core/engine/engine.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_item, slot_label, slot_one, slot_menu, slot_anchor, slot_first, slot_last };
enum {
    view_width = 300,
    view_height = 600,
    few = 3,
    second = 1,
    trap_page = 3,
    trap_back = 4,
    trap_unknown = 77,
    text_bytes = 32,
    foreign = 0xFFFFFF0,
    menu_catalog = 1,
    menu_hash = 0x51a7e,
    menu_kind = 0,
    field_kind = 1,
    menu_item_height = 40,
    menu_width = 160,
    key_tab = records_key_named_base + 3
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void order(const uint32_t *identifiers, uint32_t count) {
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        char path[text_bytes];
        char text[text_bytes];
        snprintf(path, sizeof path, "/rows/%u/id", i);
        snprintf(text, sizeof text, "run-%u", identifiers[i]);
        kit_data_text(&engine, path, text);
    }
    jui_engine_frame(&engine);
}

static uint32_t index_of_focus(const JuiEngine *target) {
    for (uint32_t i = 0; i < target->frame.target_count; i++) {
        const JuiTarget *own = &target->frame.targets[i];
        if (own->row == target->focus.row && own->item == target->focus.item) {
            return target->frame.index[own->node];
        }
    }
    return jui_row_none;
}

static void screen(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, view_width, view_height);
    kit_component(target, slot_root, "root", "List");
    kit_template(target, slot_root, slot_item, "/rows");
    kit_component(target, slot_item, "item", "Button");
    kit_child_at(target, slot_item, "child", slot_label);
    kit_component(target, slot_label, "label", "Text");
    kit_text(target, slot_label, "text", "Table");
}

static JuiScope left_from_second(void) {
    static const uint32_t all[] = {1, 2, 3};
    screen(&engine);
    order(all, few);
    const JuiFrame *frame = &engine.frame;
    engine.focus.row = jui_component_row(&engine.tables, slot_item);
    engine.focus.item = frame->item[frame->first[0] + second];
    jui_engine_frame(&engine);
    JuiFocus *focus = &engine.focus;
    JuiScope scope = {frame->row[0], frame->item[0], focus->row, focus->item, trap_page, focus->list, focus->index, focus->caret, focus->anchor};
    focus->row = jui_row_none;
    focus->item = jui_row_none;
    focus->list = jui_row_none;
    focus->index = 0;
    return scope;
}

static bool restored_with(JuiScope scope) {
    static JuiSnapshotState state;
    uint32_t place = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    engine.scopes[0] = scope;
    engine.scope_count = 1;
    screen(&twin);
    jui_replay_init(&replay, 1);
    bool applied = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    applied = applied && jui_snapshot_find(log, &place, &state) == jui_snapshot_ok;
    while (applied && entry.kind != jui_replay_state && jui_replay_next(log, &place, &entry)) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    jui_engine_frame(&twin);
    return applied && entry.kind == jui_replay_state;
}

static void a_restored_page_gives_the_focus_back(ctest_t *test) {
    JuiScope scope = left_from_second();
    CHECK(test, restored_with(scope));
    CHECK_EQ_U64(test, index_of_focus(&twin), second);
    CHECK_EQ_U64(test, twin.focus.item, scope.opener_item);
    CHECK_EQ_U64(test, twin.scope_count, 0);
}

static void a_restored_page_gives_it_to_the_next_row(ctest_t *test) {
    static const uint32_t rest[] = {1, 3};
    JuiScope scope = left_from_second();
    order(rest, few - 1);
    CHECK(test, restored_with(scope));
    CHECK_EQ_U64(test, index_of_focus(&twin), second);
    CHECK(test, twin.focus.item != scope.opener_item);
}

static void holds_nothing_foreign(ctest_t *test, JuiScope scope) {
    CHECK(test, restored_with(scope));
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.scope_count, 0);
    bool page = twin.focus.row == twin.frame.row[0] && twin.focus.item == twin.frame.item[0];
    CHECK(test, twin.focus.row == jui_row_none || page || index_of_focus(&twin) < few);
}

static void a_foreign_entry_is_harmless(ctest_t *test) {
    JuiScope good = left_from_second();
    JuiScope lost_list = good;
    lost_list.list = foreign;
    lost_list.index = foreign;
    holds_nothing_foreign(test, lost_list);
    JuiScope lost_item = good;
    lost_item.opener_item = foreign;
    lost_item.index = UINT32_MAX;
    holds_nothing_foreign(test, lost_item);
    JuiScope nowhere = {foreign, foreign, foreign, foreign, trap_page, foreign, foreign, 0, 0};
    holds_nothing_foreign(test, nowhere);
    nowhere.trap = trap_back;
    holds_nothing_foreign(test, nowhere);
    good.trap = trap_unknown;
    holds_nothing_foreign(test, good);
}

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

static const SdkComponent menu_components[] = {
    [menu_kind] = {menu_constrain, menu_measure, menu_paint, menu_event, sdk_value_scrolls_rest},
    [field_kind] = {field_constrain, field_measure, field_paint, 0, sdk_value_scrolls_all},
};

static const SdkPackage menu_package = {
    .abi_hash = sdk_abi_hash,
    .catalog_hash = menu_hash,
    .component_count = 2,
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
    jui_engine_register(&engine, &menu_package);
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
    jui_engine_register(target, &menu_package);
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

CTEST_SUITE("openers",
            {"a_restored_page_gives_the_focus_back", a_restored_page_gives_the_focus_back},
            {"a_restored_page_gives_it_to_the_next_row", a_restored_page_gives_it_to_the_next_row},
            {"a_foreign_entry_is_harmless", a_foreign_entry_is_harmless},
            {"an_opened_menu_leaves_past_its_anchor", an_opened_menu_leaves_past_its_anchor},
            {"an_opened_menu_returns_to_prior_focus", an_opened_menu_returns_to_prior_focus},
            {"a_gone_lifted_child_returns_focus_to_its_target", a_gone_lifted_child_returns_focus_to_its_target},
            {"a_gone_lifted_child_clears_when_parent_refuses", a_gone_lifted_child_clears_when_parent_refuses},
            {"a_gone_lifted_child_checks_hidden_and_item", a_gone_lifted_child_checks_hidden_and_item},
            {"a_gone_lifted_child_survives_a_snapshot", a_gone_lifted_child_survives_a_snapshot})

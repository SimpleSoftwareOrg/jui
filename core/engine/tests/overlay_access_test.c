#include <string.h>

#include "core/frame/identity.h"
#include "core/frame/panels.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_under,
    slot_other,
    slot_dialog,
    slot_ok,
    slot_popover,
    slot_anchor,
    slot_content,
    slot_target,
    slot_menu,
    slot_opener,
    slot_first,
    slot_label,
    catalog = 1,
    overlay_hash = 0x51a7e,
    panel_width = 360,
    panel_height = 200,
    menu_width = 360,
    menu_height = 120,
    missing_identity = 999999
};

enum {
    kind_dialog,
    kind_popover,
    kind_menu,
    text_dialog_open,
    text_popover_open,
    text_menu_open,
    text_note
};

static JuiEngine engine;
static const char *const texts[] = {"/dialog", "/popover", "/menu", "/note"};

static uint32_t open_of(SdkNode node, uint32_t text) {
    return sdk_number(node, sdk_model(text - text_dialog_open)) != 0 ? 1 : 0;
}

static void hide_children(SdkNode node, uint32_t from) {
    for (uint32_t i = from; i < sdk_child_count(node); i++) {
        sdk_hide(sdk_child(node, i));
    }
}

static void dialog_constrain(SdkNode node, SdkSize max) {
    if (open_of(node, text_dialog_open) == 0 || max == 0) {
        hide_children(node, 0);
        return;
    }
    sdk_overlay(node, sdk_overlay_modal);
    sdk_focus_scope(node, 1);
}

static SdkSize dialog_measure(SdkNode node, SdkSize max) {
    return open_of(node, text_dialog_open) != 0 && max > 0 ? sdk_size(panel_width, panel_height) : 0;
}

static void dialog_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    sdk_rect(point, sdk_size(panel_width, panel_height), sdk_box_card);
    sdk_place(sdk_child(node, 0), point, sdk_child_size(sdk_child(node, 0)));
    sdk_a11y(node, sdk_role_dialog, sdk_slot_count);
}

static uint32_t close_on(SdkNode node, uint32_t kind, uint32_t argument, uint32_t text) {
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    if (closing) {
        sdk_write_flag(node, sdk_model(text - text_dialog_open), 0);
    }
    return closing ? 1 : 0;
}

static uint32_t dialog_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return close_on(node, kind, argument, text_dialog_open);
}

static void popover_constrain(SdkNode node, SdkSize max) {
    if (open_of(node, text_popover_open) == 0 || max == 0) {
        hide_children(node, 1);
        return;
    }
    sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored);
}

static SdkSize popover_measure(SdkNode node, SdkSize max) {
    return max > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void popover_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
    SdkNode content = sdk_child(node, 1);
    sdk_place(content, sdk_point(0, 0), sdk_size(panel_width, panel_height));
}

static uint32_t popover_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return close_on(node, kind, argument, text_popover_open);
}

static void menu_constrain(SdkNode node, SdkSize max) {
    if (open_of(node, text_menu_open) == 0 || max == 0) {
        hide_children(node, 1);
        return;
    }
    sdk_overlay_children(node, sdk_overlay_anchored);
}

static void menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
    SdkPoint box = sdk_point(0, 0);
    SdkNode item = sdk_child(node, 1);
    sdk_place(item, sdk_point(10, 10), sdk_child_size(item));
    sdk_overlay_box(node, box, sdk_size(menu_width, menu_height), sdk_box_card);
}

static uint32_t menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return close_on(node, kind, argument, text_menu_open);
}

static const SdkComponent components[] = {
    [kind_dialog] = {dialog_constrain, dialog_measure, dialog_paint, dialog_event, 0},
    [kind_popover] = {popover_constrain, popover_measure, popover_paint, popover_event, 0},
    [kind_menu] = {menu_constrain, popover_measure, menu_paint, menu_event, sdk_value_scrolls_rest},
};

static const SdkPackage overlays = {.abi_hash = sdk_abi_hash, .catalog_hash = overlay_hash, .component_count = 3, .components = components,
                                    .text_count = 4, .texts = texts};

static void button(uint32_t slot, const char *identifier) {
    kit_component(&engine, slot, identifier, "Button");
    kit_action(&engine, slot, identifier, "/note");
}

static void screen(const char *root_type, uint32_t height) {
    static const uint32_t root[] = {slot_under, slot_other, slot_dialog, slot_popover, slot_target, slot_menu};
    static const uint32_t dialog[] = {slot_ok};
    static const uint32_t popover[] = {slot_anchor, slot_content};
    static const uint32_t menu[] = {slot_opener, slot_first};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, height);
    kit_catalog(&engine, catalog, "https://example.org/overlays.json", overlay_hash);
    kit_component(&engine, slot_root, "root", root_type);
    kit_children(&engine, slot_root, root, 6);
    button(slot_under, "under");
    button(slot_other, "other");
    kit_typed(&engine, slot_dialog, catalog, kind_dialog);
    kit_children(&engine, slot_dialog, dialog, 1);
    button(slot_ok, "ok");
    kit_typed(&engine, slot_popover, catalog, kind_popover);
    kit_children(&engine, slot_popover, popover, 2);
    button(slot_anchor, "anchor");
    button(slot_content, "content");
    button(slot_target, "target");
    kit_typed(&engine, slot_menu, catalog, kind_menu);
    kit_children(&engine, slot_menu, menu, 2);
    button(slot_opener, "opener");
    button(slot_first, "first");
    kit_data_text(&engine, "/note", "a note");
    (void)jui_engine_register(&engine, &overlays);
}

static uint32_t flag(const char *path) {
    JuiBytes bytes = {0, (uint32_t)strlen(path)};
    memcpy(&bytes.bytes, &path, sizeof path);
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), bytes);
    return found != jui_data_none && jui_data_kind(&engine.data, found) == jui_kind_bool && jui_data_flag(&engine.data, found) ? 1 : 0;
}

static uint32_t identity_of(uint32_t slot) {
    return jui_frame_identity(&engine.frame, kit_node_of(&engine, slot));
}

static SdkPoint middle_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return sdk_point(sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2,
                     sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2);
}

static bool sent_named(const char *name) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    if (outbox.length == 0 || records_check(outbox.bytes, outbox.length) == 0) {
        return false;
    }
    const void *view = outbox.bytes;
    const RecordsAction *action = view;
    if (action->header.kind != records_kind_action) {
        return false;
    }
    const uint8_t *program = records_span_bytes(&action->header, action->payload);
    RecordsOp instruction = {0, 0, 0, 0, 0};
    for (uint32_t i = 0; records_program_op(program, action->payload.length, i, &instruction); i++) {
        JuiBytes bytes = {program + instruction.offset, instruction.length};
        if (instruction.code == records_op_string && kit_text_is(bytes, name)) {
            return true;
        }
    }
    return false;
}

static bool entry_present(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return true;
        }
    }
    return false;
}

static void a_dialog_blocks_a_button_it_covers(ctest_t *test) {
    screen("Column", 400);
    kit_data_flag(&engine, "/dialog", 1);
    jui_engine_frame(&engine);
    uint32_t under = kit_node_of(&engine, slot_under);
    uint32_t dialog = kit_node_of(&engine, slot_dialog);
    SdkPoint point = middle_of(slot_under);
    CHECK(test, entry_present(under) && entry_present(dialog));
    CHECK(test, sdk_left(point) < panel_width && sdk_top(point) < panel_height);
    CHECK_EQ_U64(test, jui_engine_target_at(&engine, point), jui_row_none);
    CHECK(test, !jui_engine_a11y_reaches(&engine, identity_of(slot_under)));
    CHECK(test, !jui_engine_a11y_reaches(&engine, missing_identity));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_under), records_a11y_activate);
    (void)kit_a11y(&engine, missing_identity, records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, flag("/dialog"), 1);
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_ok)));
    (void)kit_a11y(&engine, identity_of(slot_ok), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK(test, sent_named("ok"));
}

static void an_uncovered_button_and_its_label_are_reached(ctest_t *test) {
    static const uint32_t label[] = {slot_label};
    screen("Column", 400);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Pay");
    kit_children(&engine, slot_under, label, 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_under)));
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_label)));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_under), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK(test, sent_named("under"));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_label), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK(test, sent_named("under"));
}

static void a_popover_covering_a_button_closes_and_presses_it(ctest_t *test) {
    screen("Column", 400);
    kit_data_flag(&engine, "/popover", 1);
    jui_engine_frame(&engine);
    SdkPoint point = middle_of(slot_under);
    uint32_t content = kit_node_of(&engine, slot_content);
    uint32_t hit = jui_engine_target_at(&engine, point);
    CHECK(test, hit != jui_row_none && engine.frame.targets[hit].node == content);
    CHECK_EQ_U64(test, jui_frame_overlay_over(&engine.frame, point, sdk_size(1, 1)), 0);
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_under)));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_under), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, flag("/popover"), 0);
    CHECK(test, sent_named("under"));
}

static void a_menu_covering_a_button_closes_and_presses_it(ctest_t *test) {
    screen("Column", 400);
    kit_data_flag(&engine, "/menu", 1);
    jui_engine_frame(&engine);
    SdkPoint point = middle_of(slot_other);
    CHECK(test, sdk_left(point) < menu_width && sdk_top(point) < menu_height);
    CHECK(test, jui_frame_overlay_over(&engine.frame, point, sdk_size(1, 1)) < jui_overlay_cap);
    CHECK_EQ_U64(test, jui_engine_target_at(&engine, point), jui_row_none);
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_other)));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_other), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, flag("/menu"), 0);
    CHECK(test, sent_named("other"));
}

static void a_button_scrolled_out_of_view_is_reached(ctest_t *test) {
    screen("List", 60);
    jui_engine_frame(&engine);
    SdkPoint point = middle_of(slot_target);
    CHECK(test, sdk_top(point) >= 60);
    CHECK_EQ_U64(test, jui_engine_target_at(&engine, point), jui_row_none);
    CHECK(test, jui_engine_a11y_reaches(&engine, identity_of(slot_target)));
    jui_engine_outbox_clear(&engine);
    (void)kit_a11y(&engine, identity_of(slot_target), records_a11y_activate);
    jui_engine_frame(&engine);
    CHECK(test, sent_named("target"));
}

CTEST_SUITE("overlay_access",
            { "a_dialog_blocks_a_button_it_covers", a_dialog_blocks_a_button_it_covers },
            { "an_uncovered_button_and_its_label_are_reached", an_uncovered_button_and_its_label_are_reached },
            { "a_popover_covering_a_button_closes_and_presses_it", a_popover_covering_a_button_closes_and_presses_it },
            { "a_menu_covering_a_button_closes_and_presses_it", a_menu_covering_a_button_closes_and_presses_it },
            { "a_button_scrolled_out_of_view_is_reached", a_button_scrolled_out_of_view_is_reached })

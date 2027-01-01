#include <string.h>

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
    slot_spot,
    slot_toast,
    slot_menu,
    slot_opener,
    slot_first,
    slot_second,
    catalog = 1,
    overlay_hash = 0x51a7e,
    key_tab = records_key_named_base + 3,
    key_escape = records_key_named_base + 4,
    key_f10 = records_key_named_base + 29,
    panel_width = 200,
    panel_height = 100,
    toast_ms = 1000,
    toast_side = 40,
    microseconds = 1000,
    menu_left = 190,
    menu_top = 290,
    menu_inset = 10,
    menu_side = 100,
    menu_gap = 380
};

enum {
    kind_dialog,
    kind_popover,
    kind_spot,
    kind_toast,
    kind_menu,
    text_dialog_open,
    text_popover_open,
    text_toast_open,
    text_note,
    text_menu_open
};

static JuiEngine engine;
static uint32_t contexts;
static SdkPoint context_at;
static uint32_t described;
static uint32_t dismiss_reason;
static bool keep_popover;

static const char *const texts[] = {"/dialog", "/popover", "/toast", "/note", "/menu"};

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
    SdkPoint panel = sdk_point(sdk_left(point) + (sdk_width(size) - panel_width) / 2, sdk_top(point) + (sdk_height(size) - panel_height) / 2);
    sdk_rect(panel, sdk_size(panel_width, panel_height), sdk_box_card);
    sdk_place(sdk_child(node, 0), panel, sdk_child_size(sdk_child(node, 0)));
    sdk_a11y(node, sdk_role_dialog, sdk_slot_count);
    sdk_a11y_description(node, sdk_model(text_note - text_dialog_open));
    described += sdk_parent(sdk_child(node, 0)) == node ? 1 : 0;
}

static uint32_t close_on(SdkNode node, uint32_t kind, uint32_t argument, uint32_t text) {
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    dismiss_reason = kind == sdk_event_dismiss ? argument : dismiss_reason;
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
    sdk_place(content, sdk_point(sdk_left(point), sdk_top(point) + sdk_height(size)), sdk_child_size(content));
}

static uint32_t popover_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_dismiss && argument == 3 && keep_popover) {
        dismiss_reason = argument;
        return 0;
    }
    return close_on(node, kind, argument, text_popover_open);
}

static SdkSize spot_measure(SdkNode node, SdkSize max) {
    return max > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void spot_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
}

static uint32_t spot_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_context || node == sdk_node_none) {
        return 0;
    }
    contexts++;
    context_at = argument;
    return 1;
}

static SdkSize toast_measure(SdkNode node, SdkSize max) {
    return open_of(node, text_toast_open) != 0 && max > 0 ? sdk_size(toast_side, toast_side) : 0;
}

static void toast_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (open_of(node, text_toast_open) == 0) {
        sdk_set_state(node, 0);
        return;
    }
    if (sdk_state(node) == 0) {
        sdk_set_state(node, sdk_now_ms() + 1);
    }
    uint32_t elapsed = sdk_now_ms() + 1 - sdk_state(node);
    if (elapsed >= toast_ms) {
        sdk_write_flag(node, sdk_model(text_toast_open - text_dialog_open), 0);
        return;
    }
    sdk_wake_after(node, toast_ms - elapsed);
    sdk_rect(point, size, sdk_box_card);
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
    uint32_t top = menu_top + menu_inset;
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkNode item = sdk_child(node, i);
        sdk_place(item, sdk_point(menu_left + menu_inset, top), sdk_child_size(item));
        top += sdk_height(sdk_child_size(item));
    }
    sdk_overlay_box(node, sdk_point(menu_left, menu_top), sdk_size(menu_side * 2, menu_side), sdk_box_card);
}

static uint32_t menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return close_on(node, kind, argument, text_menu_open);
}

static const SdkComponent components[] = {
    [kind_dialog] = {dialog_constrain, dialog_measure, dialog_paint, dialog_event, 0},
    [kind_popover] = {popover_constrain, popover_measure, popover_paint, popover_event, 0},
    [kind_spot] = {0, spot_measure, spot_paint, spot_event, 0},
    [kind_toast] = {0, toast_measure, toast_paint, 0, 0},
    [kind_menu] = {menu_constrain, popover_measure, menu_paint, menu_event, sdk_value_scrolls_rest},
};

static const SdkPackage overlays = {.abi_hash = sdk_abi_hash, .catalog_hash = overlay_hash, .component_count = 5, .components = components,
                                    .text_count = 5, .texts = texts};

static void button(uint32_t slot, const char *identifier, const char *label) {
    kit_component(&engine, slot, identifier, "Button");
    kit_action(&engine, slot, identifier, "/note");
    (void)label;
}

static void menu_children(void) {
    static const uint32_t menu[] = {slot_opener, slot_first, slot_second};
    kit_typed(&engine, slot_menu, catalog, kind_menu);
    kit_children(&engine, slot_menu, menu, 3);
    button(slot_opener, "opener", "Opener");
    button(slot_first, "first", "First");
    button(slot_second, "second", "Second");
}

static void screen(void) {
    static const uint32_t root[] = {slot_under, slot_other, slot_dialog, slot_popover, slot_spot, slot_toast, slot_menu};
    static const uint32_t dialog[] = {slot_ok};
    static const uint32_t popover[] = {slot_anchor, slot_content};
    static const uint32_t spot[] = {slot_target};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 400);
    kit_catalog(&engine, catalog, "https://example.org/overlays.json", overlay_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 7);
    button(slot_under, "under", "Under");
    button(slot_other, "other", "Other");
    kit_typed(&engine, slot_dialog, catalog, kind_dialog);
    kit_children(&engine, slot_dialog, dialog, 1);
    button(slot_ok, "ok", "Ok");
    kit_typed(&engine, slot_popover, catalog, kind_popover);
    kit_children(&engine, slot_popover, popover, 2);
    button(slot_anchor, "anchor", "Anchor");
    button(slot_content, "content", "Content");
    kit_typed(&engine, slot_spot, catalog, kind_spot);
    kit_children(&engine, slot_spot, spot, 1);
    button(slot_target, "target", "Target");
    kit_typed(&engine, slot_toast, catalog, kind_toast);
    menu_children();
    kit_data_text(&engine, "/note", "a note");
    (void)jui_engine_register(&engine, &overlays);
    contexts = 0;
    described = 0;
}

static void set_flag(const char *path, uint32_t value) {
    kit_data_flag(&engine, path, value);
}

static uint32_t flag(const char *path) {
    JuiBytes bytes = {0, (uint32_t)strlen(path)};
    memcpy(&bytes.bytes, &path, sizeof path);
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), bytes);
    return found != jui_data_none && jui_data_kind(&engine.data, found) == jui_kind_bool && jui_data_flag(&engine.data, found) ? 1 : 0;
}

static KitPlace middle_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    KitPlace place = {sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) / 2,
                      sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2, 0};
    return place;
}

static void click(uint32_t slot) {
    jui_engine_frame(&engine);
    KitPlace place = middle_of(slot);
    kit_click(&engine, place.left, place.top);
    jui_engine_frame(&engine);
}

static uint32_t focused_row(void) {
    return engine.focus.row;
}

static uint32_t row_of(uint32_t slot) {
    return engine.frame.row[kit_node_of(&engine, slot)];
}

static uint32_t last_draw_node(void) {
    return engine.frame.draw_count > 0 ? engine.frame.draws[engine.frame.draw_count - 1].node : jui_row_none;
}

static bool scrim_before_dialog(void) {
    uint32_t dialog = kit_node_of(&engine, slot_dialog);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_scrim) {
            return engine.frame.draws[i].node == dialog && i + 1 < engine.frame.draw_count;
        }
    }
    return false;
}

static void a_modal_overlay_draws_last_over_a_scrim_and_blocks_the_page(ctest_t *test) {
    screen();
    set_flag("/dialog", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    CHECK(test, scrim_before_dialog());
    CHECK(test, jui_frame_within(&engine.frame, last_draw_node(), kit_node_of(&engine, slot_dialog)));
    CHECK_EQ_U64(test, engine.frame.size[kit_node_of(&engine, slot_dialog)], engine.viewport);
    CHECK_EQ_U64(test, engine.frame.description_count, 1);
    CHECK(test, described > 0);
    click(slot_under);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, flag("/dialog"), 0);
}

static void a_trapping_scope_takes_the_focus_and_gives_it_back(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, focused_row(), row_of(slot_under));
    set_flag("/dialog", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_row(), row_of(slot_ok));
    kit_key(&engine, key_tab, 0);
    CHECK_EQ_U64(test, focused_row(), row_of(slot_ok));
    kit_key(&engine, key_escape, 0);
    CHECK_EQ_U64(test, flag("/dialog"), 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_row(), row_of(slot_under));
    CHECK_EQ_U64(test, engine.scope_count, 0);
}

static void an_anchored_overlay_closes_on_a_press_outside(ctest_t *test) {
    screen();
    set_flag("/popover", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    uint32_t anchor = kit_node_of(&engine, slot_anchor);
    uint32_t content = kit_node_of(&engine, slot_content);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[content]), sdk_top(engine.frame.point[anchor]) + sdk_height(engine.frame.size[anchor]));
    click(slot_content);
    CHECK_EQ_U64(test, flag("/popover"), 1);
    click(slot_other);
    CHECK_EQ_U64(test, flag("/popover"), 0);
    CHECK_EQ_U64(test, engine.open_count, 0);
}

static uint32_t panel_draw(void) {
    uint32_t entry = engine.frame.parent[kit_node_of(&engine, slot_first)];
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == entry && draw->style == sdk_box_card && draw->clip == 0) {
            return i;
        }
    }
    return jui_row_none;
}

static bool drawn_after(uint32_t slot, uint32_t index) {
    uint32_t node = kit_node_of(&engine, slot);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].node == node && i < index) {
            return false;
        }
    }
    return true;
}

static void lifted_children_share_one_overlay_over_a_panel(ctest_t *test) {
    screen();
    set_flag("/menu", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    uint32_t panel = panel_draw();
    CHECK(test, panel != jui_row_none);
    CHECK(test, drawn_after(slot_first, panel) && drawn_after(slot_second, panel + 1));
    CHECK(test, !drawn_after(slot_target, panel));
    uint32_t first = kit_node_of(&engine, slot_first);
    CHECK_EQ_U64(test, engine.frame.point[first], sdk_point(menu_left + menu_inset, menu_top + menu_inset));
    kit_click(&engine, menu_gap, menu_gap);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, flag("/menu"), 1);
    click(slot_first);
    CHECK(test, jui_engine_outbox(&engine).length > 0);
    CHECK_EQ_U64(test, flag("/menu"), 1);
    click(slot_other);
    CHECK_EQ_U64(test, flag("/menu"), 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

static void right_click_long_press_and_the_menu_key_send_context(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    KitPlace place = middle_of(slot_target);
    kit_right_press(&engine, place.left, place.top);
    CHECK_EQ_U64(test, contexts, 1);
    CHECK(test, context_at != 0);
    kit_pointer(&engine, records_pointer_up, place.left, place.top);
    place.time = microseconds;
    kit_pointer_at(&engine, records_pointer_down, place);
    CHECK(test, !jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    CHECK_EQ_U64(test, jui_engine_hold_at(&engine), microseconds + jui_long_press_us);
    place.time = microseconds + jui_long_press_us / 2;
    kit_pointer_at(&engine, records_pointer_move, place);
    CHECK_EQ_U64(test, contexts, 1);
    place.time = microseconds + jui_long_press_us;
    kit_pointer_at(&engine, records_pointer_move, place);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, contexts, 2);
    CHECK_EQ_U64(test, jui_engine_hold_at(&engine), UINT64_MAX);
    kit_tick(&engine, place.time + microseconds);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    kit_key(&engine, key_f10, records_modifier_shift);
    CHECK_EQ_U64(test, contexts, 3);
}

static void the_clock_alone_never_makes_a_long_press(ctest_t *test) {
    screen();
    jui_engine_frame(&engine);
    KitPlace place = middle_of(slot_target);
    place.time = microseconds;
    kit_pointer_at(&engine, records_pointer_down, place);
    uint32_t before = contexts;
    for (uint32_t late = 1; late <= 20; late++) {
        kit_tick(&engine, microseconds + late * jui_long_press_us / 2);
        jui_engine_frame(&engine);
    }
    CHECK_EQ_U64(test, contexts, before);
    CHECK(test, engine.press.active);
    place.time = microseconds + 60000;
    kit_pointer_at(&engine, records_pointer_up, place);
    CHECK_EQ_U64(test, contexts, before);
    place.time = 20 * microseconds;
    kit_pointer_at(&engine, records_pointer_down, place);
    place.time += jui_long_press_us + 100000;
    kit_pointer_at(&engine, records_pointer_up, place);
    CHECK_EQ_U64(test, contexts, before + 1);
}

static void a_wake_asks_for_a_frame_at_its_time(ctest_t *test) {
    screen();
    kit_tick(&engine, microseconds);
    set_flag("/toast", 1);
    jui_engine_frame(&engine);
    CHECK(test, jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), microseconds + toast_ms * microseconds);
    kit_tick(&engine, microseconds + toast_ms * microseconds / 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, flag("/toast"), 1);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), microseconds + toast_ms * microseconds);
    kit_tick(&engine, microseconds + toast_ms * microseconds);
    jui_engine_frame(&engine);
    CHECK(test, !jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    CHECK_EQ_U64(test, flag("/toast"), 0);
}

static void a_menu_of_a_row_scrolled_in_part_stands_beside_it(ctest_t *test) {
    screen();
    set_flag("/menu", 1);
    jui_engine_frame(&engine);
    JuiFrame *frame = &engine.frame;
    JuiOverlay *menu = &frame->overlays[0];
    uint32_t item = frame->first[menu->node];
    uint32_t top = sdk_top(menu->box.point);
    uint32_t item_top = sdk_top(frame->point[item]);
    frame->scrolls[0] = (JuiScroll){.node = frame->parent[menu->caller], .axis = sdk_axis_vertical, .over = 30};
    frame->scroll_count = 1;
    jui_frame_overlay_panel(&engine, 0);
    CHECK_EQ_U64(test, sdk_top(menu->box.point), top - 30);
    CHECK_EQ_U64(test, sdk_top(frame->point[item]), item_top - 30);
    CHECK_EQ_U64(test, frame->draws[frame->draw_count - 1].node, menu->node);
}

static void a_scrolled_caller_sends_dismiss_three(ctest_t *test) {
    screen();
    kit_viewport(&engine, 400, 60);
    dismiss_reason = 99;
    keep_popover = true;
    set_flag("/popover", 1);
    jui_engine_frame(&engine);
    CHECK(test, dismiss_reason == 3 && flag("/popover") == 1 && engine.frame.overlay_count == 1);
    set_flag("/popover", 0);
    set_flag("/menu", 1);
    dismiss_reason = 99;
    jui_engine_frame(&engine);
    CHECK(test, dismiss_reason == 3 && flag("/menu") == 0 && engine.frame.overlay_count == 0);
    keep_popover = false;
}

CTEST_SUITE("overlay",
            { "a_scrolled_caller_sends_dismiss_three", a_scrolled_caller_sends_dismiss_three },
            { "a_menu_of_a_row_scrolled_in_part_stands_beside_it", a_menu_of_a_row_scrolled_in_part_stands_beside_it },
            { "a_modal_overlay_draws_last_over_a_scrim_and_blocks_the_page", a_modal_overlay_draws_last_over_a_scrim_and_blocks_the_page },
            { "a_trapping_scope_takes_the_focus_and_gives_it_back", a_trapping_scope_takes_the_focus_and_gives_it_back },
            { "an_anchored_overlay_closes_on_a_press_outside", an_anchored_overlay_closes_on_a_press_outside },
            { "lifted_children_share_one_overlay_over_a_panel", lifted_children_share_one_overlay_over_a_panel },
            { "the_clock_alone_never_makes_a_long_press", the_clock_alone_never_makes_a_long_press },
            { "right_click_long_press_and_the_menu_key_send_context", right_click_long_press_and_the_menu_key_send_context },
            { "a_wake_asks_for_a_frame_at_its_time", a_wake_asks_for_a_frame_at_its_time })

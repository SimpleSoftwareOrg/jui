#include "ctest/ctest.h"
#include "overlay_kit.h"

#include <string.h>

static void add_range(uint32_t slot) {
    ok_add_form(slot, "stay", ok_range_kind);
    ok_prop_text(ok_range_label, "Stay");
    ok_prop_path(ok_range_start, "/from");
    ok_prop_path(ok_range_end, "/to");
    ok_prop_path(ok_range_open, "/open");
    ok_set_text("/from", "2026-12-24");
    ok_set_text("/to", "2026-12-27");
    ok_set_bool("/open", false);
}

static void add_select(uint32_t slot) {
    uint32_t option = ok_slot_option;
    ok_add_form(slot, "drink", ok_select_kind);
    ok_prop_text(ok_select_label, "Drink");
    ok_prop_path(ok_select_value, "/drink");
    ok_prop_path(ok_select_open, "/select_open");
    ok_add_form(option, "tea", 1);
    ok_prop_text(ok_option_label, "Tea");
    ok_prop_text(ok_option_value, "tea");
    ok_set_kids(slot, &option, 1);
    ok_set_bool("/select_open", true);
}

static void check_range_no_move(ctest_t *test, uint32_t width, uint32_t scale) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(width, ok_tall_page, scale);
    ok_add_basic(ok_slot_root, "Column");
    add_range(ok_slot_field);
    ok_add_button(ok_slot_after, ok_slot_after_text, "below");
    ok_set_kids(ok_slot_root, kids, 2);
    jui_engine_frame(&ok_state.engine);
    SdkPoint before = ok_state.engine.frame.point[ok_node_of(ok_slot_after)];
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    CHECK_EQ_U64(test, ok_state.engine.frame.point[ok_node_of(ok_slot_after)], before);
    CHECK_EQ_U64(test, ok_state.engine.frame.overlay_count, 1);
}

static void opening_moves_nothing_across_sizes(ctest_t *test) {
    check_range_no_move(test, ok_width_narrow, ok_scale_normal);
    check_range_no_move(test, ok_width_narrow, ok_scale_double);
    check_range_no_move(test, ok_width_phone, ok_scale_normal);
    check_range_no_move(test, ok_width_phone, ok_scale_double);
    check_range_no_move(test, ok_width_wide, ok_scale_normal);
    check_range_no_move(test, ok_width_wide, ok_scale_double);
}

static void in_dialog_moves_nothing(ctest_t *test) {
    uint32_t root_kids[2] = {ok_slot_opener, ok_slot_dialog}, body_kids[2] = {ok_slot_field, ok_slot_after}, card = ok_slot_card;
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_button(ok_slot_opener, ok_slot_button_text, "open");
    ok_add_dialog(ok_slot_dialog, "Dates");
    ok_add_basic(ok_slot_card, "Column");
    add_range(ok_slot_field);
    ok_add_button(ok_slot_after, ok_slot_after_text, "save");
    ok_set_kids(ok_slot_card, body_kids, 2);
    ok_set_kids(ok_slot_dialog, &card, 1);
    ok_set_kids(ok_slot_root, root_kids, 2);
    jui_engine_frame(&ok_state.engine);
    SdkPoint before = ok_state.engine.frame.point[ok_node_of(ok_slot_after)];
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    CHECK_EQ_U64(test, ok_state.engine.frame.point[ok_node_of(ok_slot_after)], before);
    CHECK_EQ_U64(test, ok_state.engine.frame.overlay_count, 2);
}

static void add_card_column(const uint32_t *kids, uint32_t count) {
    uint32_t inner = ok_slot_inner;
    ok_add_basic(ok_slot_card, "Card");
    ok_add_basic(ok_slot_inner, "Column");
    ok_set_kids(ok_slot_inner, kids, count);
    ok_set_kids(ok_slot_card, &inner, 1);
}

static void in_scrolled_card_moves_nothing(ctest_t *test) {
    uint32_t root_kids[2] = {ok_slot_card, ok_slot_extra}, card_kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_range(ok_slot_field);
    ok_add_button(ok_slot_after, ok_slot_after_text, "next");
    add_card_column(card_kids, 2);
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    ok_set_kids(ok_slot_root, root_kids, 2);
    jui_engine_frame(&ok_state.engine);
    ok_scroll_wheel(ok_width_narrow / ok_halves, ok_short_page / ok_halves, ok_wheel_step);
    const JuiScroll *page = jui_frame_scroll_of(&ok_state.engine.frame, ok_node_of(ok_slot_root));
    CHECK(test, page != 0 && page->offset == ok_wheel_step);
    SdkPoint before = ok_state.engine.frame.point[ok_node_of(ok_slot_after)];
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    CHECK_EQ_U64(test, ok_state.engine.frame.point[ok_node_of(ok_slot_after)], before);
    CHECK_EQ_U64(test, ok_state.engine.frame.overlay_count, 1);
}

static void last_field_opens_upwards(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_field};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_basic(ok_slot_extra, "Column");
    ok_prop_weight(1);
    add_range(ok_slot_field);
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t field = ok_node_of(ok_slot_field);
    uint32_t pane = ok_pane_of(ok_slot_field);
    CHECK(test, pane != jui_row_none && ok_state.engine.frame.overlay_count == 1);
    if (pane != jui_row_none) {
        JuiRect box = ok_state.engine.frame.overlays[0].box;
        CHECK(test, sdk_top(box.point) + sdk_height(box.size) <= sdk_top(ok_state.engine.frame.point[field]));
        CHECK(test, sdk_top(box.point) + sdk_height(box.size) <= ok_short_page);
    }
}

static void click_day(ctest_t *test, const char *wanted) {
    const JuiA11yRow *day = ok_find_row(wanted);
    CHECK(test, day != 0);
    if (day != 0) {
        ok_click(sdk_left(day->point) + ok_hit_inset, sdk_top(day->point) + ok_hit_inset);
    }
}

static void press_beside_and_over_button(ctest_t *test) {
    uint32_t kids[3] = {ok_slot_field, ok_slot_after, ok_slot_button};
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_range(ok_slot_field);
    ok_add_button(ok_slot_after, ok_slot_after_text, "under");
    ok_add_button(ok_slot_button, ok_slot_button_text, "beside");
    ok_set_kids(ok_slot_root, kids, 3);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    click_day(test, "2026-12-15");
    uint32_t btn_y = sdk_top(ok_state.engine.frame.point[ok_node_of(ok_slot_button)]) + ok_row_pad;
    CHECK(test, ok_state.engine.action_count == 0 && ok_state.engine.frame.description_count == 1);
    CHECK(test, ok_data_is("/from", "2026-12-24") && ok_data_flag("/open"));
    ok_click(ok_width_wide - ok_edge_inset, btn_y);
    CHECK(test, !ok_data_flag("/open") && ok_state.engine.action_count == 0);
    ok_click(ok_width_wide - ok_edge_inset, btn_y);
    CHECK_EQ_U64(test, ok_state.engine.action_count, 1);
}

static void page_scroll_matches_select(ctest_t *test) {
    uint32_t select_kids[2] = {ok_slot_select, ok_slot_extra}, range_kids[2] = {ok_slot_field, ok_slot_extra};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_select(ok_slot_select);
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    ok_set_kids(ok_slot_root, select_kids, 2);
    jui_engine_frame(&ok_state.engine);
    ok_scroll_wheel(ok_width_narrow - ok_edge_inset, ok_short_page - ok_edge_inset, ok_wheel_step);
    bool select_stays = ok_data_flag("/select_open");
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_range(ok_slot_field);
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    ok_set_kids(ok_slot_root, range_kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_scroll_wheel(ok_width_narrow - ok_edge_inset, ok_short_page - ok_edge_inset, ok_wheel_step);
    CHECK_EQ_U64(test, ok_data_flag("/open") ? 1 : 0, select_stays ? 1 : 0);
}

static void finger_scrolls_cut_panel_not_page(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_double);
    ok_add_basic(ok_slot_root, "Column");
    add_range(ok_slot_field);
    ok_add_tall_card(ok_slot_after, ok_slot_after_text);
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t pane = ok_pane_of(ok_slot_field);
    const JuiScroll *page = jui_frame_scroll_of(&ok_state.engine.frame, ok_node_of(ok_slot_root));
    uint32_t page_before = page != 0 ? page->offset : 0;
    CHECK(test, pane != jui_row_none && jui_frame_scroll_of(&ok_state.engine.frame, pane) != 0);
    ok_drag_panel_up(0);
    const JuiScroll *panel = pane != jui_row_none ? jui_frame_scroll_of(&ok_state.engine.frame, pane) : 0;
    page = jui_frame_scroll_of(&ok_state.engine.frame, ok_node_of(ok_slot_root));
    CHECK(test, panel != 0 && panel->offset > 0 && (page != 0 ? page->offset : 0) == page_before);
}

static bool panel_drawn_at(JuiRect box) {
    const JuiFrame *frame = &ok_state.engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_rect && draw->point == box.point && draw->size == box.size) {
            return true;
        }
    }
    return false;
}

static void open_above_short_field(void) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_field};
    ok_start(ok_width_narrow, ok_width_narrow, ok_scale_double);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_basic(ok_slot_extra, "Column");
    ok_prop_weight(1);
    add_range(ok_slot_field);
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
}

static void press_where_day_is_cut_off_misses_it(ctest_t *test) {
    open_above_short_field();
    const OkMirrorItem *cut = ok_mirror_named("2026-12-28");
    CHECK(test, cut != 0 && cut->height == 0);
    const JuiA11yRow *day = ok_find_row("2026-12-28");
    CHECK(test, day != 0);
    if (day != 0) {
        ok_click(sdk_left(day->point) + ok_hit_inset, sdk_top(day->point) + ok_hit_inset);
        CHECK(test, ok_state.engine.frame.description_count == 0 && ok_data_is("/from", "2026-12-24"));
    }
}

static void finger_moves_days_under_standing_panel(ctest_t *test) {
    open_above_short_field();
    const OkMirrorItem *first = ok_mirror_named("2026-12-01");
    CHECK(test, first != 0 && first->height > 0);
    int32_t before = first != 0 ? first->top : 0;
    JuiRect box = ok_state.engine.frame.overlays[0].box;
    CHECK(test, panel_drawn_at(box));
    ok_drag_panel_up(0);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    first = ok_mirror_named("2026-12-01");
    CHECK(test, first != 0 && first->top < before);
    JuiRect after = ok_state.engine.frame.overlays[0].box;
    CHECK(test, after.point == box.point && after.size == box.size && panel_drawn_at(box));
}

static void check_mirror_open(ctest_t *test) {
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    const OkMirrorItem *open_field = ok_mirror_named("Stay");
    const OkMirrorItem *day = ok_mirror_named("2026-12-15");
    CHECK_EQ_U64(test, ok_mirror_count("Stay"), 1);
    CHECK_EQ_U64(test, ok_mirror_count("2026-12-15"), 1);
    CHECK(test, open_field != 0 && day != 0 && ok_under_id(day, open_field->node_id));
}

static void mirror_holds_days_under_field_once(ctest_t *test) {
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    add_range(ok_slot_root);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    const OkMirrorItem *closed = ok_mirror_named("Stay");
    CHECK_EQ_U64(test, ok_state.engine.frame.a11y_count, 1);
    CHECK_EQ_U64(test, ok_state.item_count, 1);
    CHECK(test, closed != 0 && strcmp(closed->value, "2026-12-24 - 2026-12-27") == 0);
    check_mirror_open(test);
}

static void scrolled_out_of_view_hides_overlay(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_field};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    add_range(ok_slot_field);
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t field = ok_node_of(ok_slot_field), pane = ok_pane_of(ok_slot_field);
    JuiFrame *frame = &ok_state.engine.frame;
    CHECK(test, sdk_top(frame->point[field]) >= ok_short_page && pane != jui_row_none);
    CHECK(test, frame->overlay_count == 1 && frame->overlays[0].boxed == 0 && jui_frame_hidden(frame, pane));
}

static void select_stays_when_scrolled_off(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_select};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    add_select(ok_slot_select);
    ok_set_kids(ok_slot_root, kids, 2);
    jui_engine_frame(&ok_state.engine);
    uint32_t field = ok_node_of(ok_slot_select), pane = ok_pane_of(ok_slot_select);
    JuiFrame *frame = &ok_state.engine.frame;
    CHECK(test, sdk_top(frame->point[field]) >= ok_short_page && pane != jui_row_none);
    CHECK(test, frame->overlay_count == 1 && !jui_frame_hidden(frame, pane));
}

static void field_stays_seen_when_short_room(ctest_t *test) {
    uint32_t kids[3] = {ok_slot_extra, ok_slot_button, ok_slot_field};
    ok_start(ok_width_narrow, ok_width_narrow, ok_scale_double);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_button(ok_slot_extra, ok_slot_card_text, "Top");
    ok_add_button(ok_slot_button, ok_slot_button_text, "Mid");
    add_range(ok_slot_field);
    ok_set_kids(ok_slot_root, kids, 3);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    JuiFrame *frame = &ok_state.engine.frame;
    uint32_t field = ok_node_of(ok_slot_field);
    JuiRect box = frame->overlays[0].box;
    uint32_t field_bottom = sdk_top(frame->point[field]) + sdk_height(frame->size[field]);
    CHECK(test, sdk_top(box.point) >= field_bottom || sdk_top(box.point) + sdk_height(box.size) <= sdk_top(frame->point[field]));
}

CTEST_SUITE("overlay_fields",
            { "opening_moves_nothing_across_sizes", opening_moves_nothing_across_sizes },
            { "in_dialog_moves_nothing", in_dialog_moves_nothing },
            { "in_scrolled_card_moves_nothing", in_scrolled_card_moves_nothing },
            { "last_field_opens_upwards", last_field_opens_upwards },
            { "press_beside_and_over_button", press_beside_and_over_button },
            { "page_scroll_matches_select", page_scroll_matches_select },
            { "finger_scrolls_cut_panel_not_page", finger_scrolls_cut_panel_not_page },
            { "mirror_holds_days_under_field_once", mirror_holds_days_under_field_once },
            { "scrolled_out_of_view_hides_overlay", scrolled_out_of_view_hides_overlay },
            { "select_stays_when_scrolled_off", select_stays_when_scrolled_off },
            { "press_where_day_is_cut_off_misses_it", press_where_day_is_cut_off_misses_it },
            { "finger_moves_days_under_standing_panel", finger_moves_days_under_standing_panel },
            { "field_stays_seen_when_short_room", field_stays_seen_when_short_room })

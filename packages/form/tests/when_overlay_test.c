#include "ctest/ctest.h"
#include "core/frame/view.h"
#include "overlay_kit.h"

#include <string.h>

enum {
    when_slot_second = 14,
    when_short_win = 320,
    when_drag_step = 40,
    when_drag_end = 120,
    when_mix = 31,
    when_style_at = 8,
    when_point_at = 16
};

static void add_when(uint32_t slot, const char *name, const char *value_path, const char *open_path) {
    ok_add_form(slot, name, ok_when_kind);
    ok_prop_text(ok_when_label, name);
    ok_prop_path(ok_when_value, value_path);
    ok_prop_path(ok_when_open, open_path);
    ok_prop_bool(ok_when_time, true);
    ok_prop_num(ok_when_step, 15);
    ok_set_text(value_path, "2027-01-09T20:00");
    ok_set_bool(open_path, false);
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

static void check_when_no_move(ctest_t *test, uint32_t width, uint32_t scale) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(width, ok_tall_page, scale);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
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
    check_when_no_move(test, ok_width_narrow, ok_scale_normal);
    check_when_no_move(test, ok_width_narrow, ok_scale_double);
    check_when_no_move(test, ok_width_phone, ok_scale_normal);
    check_when_no_move(test, ok_width_phone, ok_scale_double);
    check_when_no_move(test, ok_width_wide, ok_scale_normal);
    check_when_no_move(test, ok_width_wide, ok_scale_double);
}

static void in_dialog_moves_nothing(ctest_t *test) {
    uint32_t root_kids[2] = {ok_slot_opener, ok_slot_dialog}, body_kids[2] = {ok_slot_field, ok_slot_after}, card = ok_slot_card;
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_button(ok_slot_opener, ok_slot_button_text, "open");
    ok_add_dialog(ok_slot_dialog, "When");
    ok_add_basic(ok_slot_card, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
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
    add_when(ok_slot_field, "Slot", "/when", "/open");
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

static void last_field_opens_upwards_and_fits(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_field};
    ok_start(ok_width_narrow, when_short_win, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_basic(ok_slot_extra, "Column");
    ok_prop_weight(1);
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t field = ok_node_of(ok_slot_field);
    uint32_t pane = ok_pane_of(ok_slot_field);
    CHECK(test, pane != jui_row_none && ok_state.engine.frame.overlay_count == 1);
    if (pane != jui_row_none) {
        JuiRect box = ok_state.engine.frame.overlays[0].box;
        uint32_t face = ok_state.engine.frame.first[pane];
        JuiView view;
        jui_frame_view(&ok_state.engine.frame, face, ok_state.engine.frame.clip[face], &view);
        CHECK(test, sdk_top(box.point) + sdk_height(box.size) <= sdk_top(ok_state.engine.frame.point[field]));
        CHECK(test, sdk_height(box.size) <= when_short_win && (int64_t)view.down.end <= (int64_t)sdk_top(box.point) + sdk_height(box.size));
        CHECK(test, sdk_top(ok_state.engine.frame.point[field]) + sdk_height(ok_state.engine.frame.size[field]) <= when_short_win);
    }
}

static void check_when_layout(ctest_t *test, uint32_t width, bool beside) {
    ok_start(width, ok_tall_page, ok_scale_normal);
    add_when(ok_slot_root, "Slot", "/when", "/open");
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    const JuiA11yRow *day = ok_find_row("2027-01-31");
    const JuiA11yRow *list = ok_find_row("Times");
    CHECK_EQ_U64(test, ok_state.engine.frame.overlay_count, 1);
    CHECK(test, day != 0 && list != 0);
    if (day == 0 || list == 0) {
        return;
    }
    bool right = sdk_left(list->point) > sdk_left(day->point) + sdk_width(day->size);
    bool below = sdk_top(list->point) > sdk_top(day->point) + sdk_height(day->size);
    CHECK(test, beside ? right : below);
}

static void wide_side_by_side_narrow_below(ctest_t *test) {
    check_when_layout(test, ok_width_wide, true);
    check_when_layout(test, ok_width_narrow, false);
}

static void click_row(ctest_t *test, const char *wanted) {
    const JuiA11yRow *row = ok_find_row(wanted);
    CHECK(test, row != 0);
    if (row != 0) {
        ok_click(sdk_left(row->point) + ok_hit_inset, sdk_top(row->point) + ok_hit_inset);
    }
}

static void press_beside_and_over_button(ctest_t *test) {
    uint32_t kids[3] = {ok_slot_field, ok_slot_after, ok_slot_button};
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_add_button(ok_slot_after, ok_slot_after_text, "under");
    ok_add_button(ok_slot_button, ok_slot_button_text, "beside");
    ok_set_kids(ok_slot_root, kids, 3);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    click_row(test, "2027-01-15");
    uint32_t btn_y = sdk_top(ok_state.engine.frame.point[ok_node_of(ok_slot_button)]) + ok_row_pad;
    CHECK(test, ok_state.engine.action_count == 0 && ok_data_is("/when", "2027-01-15T20:00") && ok_data_flag("/open"));
    ok_click(ok_width_wide - ok_edge_inset, btn_y);
    CHECK(test, !ok_data_flag("/open") && ok_state.engine.action_count == 0);
    ok_click(ok_width_wide - ok_edge_inset, btn_y);
    CHECK_EQ_U64(test, ok_state.engine.action_count, 1);
}

static void page_scroll_matches_select(ctest_t *test) {
    uint32_t select_kids[2] = {ok_slot_select, ok_slot_extra}, when_kids[2] = {ok_slot_field, ok_slot_extra};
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
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    ok_set_kids(ok_slot_root, when_kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_scroll_wheel(ok_width_narrow - ok_edge_inset, ok_short_page - ok_edge_inset, ok_wheel_step);
    CHECK_EQ_U64(test, ok_data_flag("/open") ? 1 : 0, select_stays ? 1 : 0);
}

static void finger_scrolls_cut_panel_not_page(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_double);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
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

static void check_when_mirror_open(ctest_t *test) {
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    const OkMirrorItem *field = ok_mirror_named("Slot");
    const OkMirrorItem *day = ok_mirror_named("2027-01-15");
    const OkMirrorItem *slot_time = ok_mirror_named("20:00");
    CHECK_EQ_U64(test, ok_mirror_count("Slot"), 1);
    CHECK_EQ_U64(test, ok_mirror_count("2027-01-15"), 1);
    CHECK_EQ_U64(test, ok_mirror_count("20:00"), 1);
    CHECK(test, field != 0 && strcmp(field->value, "Sat 9 Jan 2027, 20:00") == 0);
    CHECK(test, field != 0 && day != 0 && ok_under_id(day, field->node_id));
    CHECK(test, field != 0 && slot_time != 0 && ok_under_id(slot_time, field->node_id));
}

static void mirror_holds_days_and_times_once(ctest_t *test) {
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    add_when(ok_slot_root, "Slot", "/when", "/open");
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    const OkMirrorItem *closed = ok_mirror_named("Slot");
    CHECK_EQ_U64(test, ok_state.item_count, 1);
    CHECK(test, closed != 0 && strcmp(closed->value, "Sat 9 Jan 2027, 20:00") == 0);
    check_when_mirror_open(test);
}

static void check_active(ctest_t *test, const char *wanted) {
    const JuiA11yRow *row = ok_find_row(wanted);
    CHECK(test, row != 0 && (row->flags & sdk_a11y_active) != 0);
}

static void check_escape_and_tab(ctest_t *test, uint32_t first_row) {
    ok_key_named(records_named_escape);
    CHECK(test, !ok_data_flag("/open") && ok_state.engine.focus.row == first_row);
    ok_key_named(records_named_enter);
    ok_key_named(records_named_tab);
    CHECK(test, !ok_data_flag("/open") && ok_state.engine.focus.row != first_row);
}

static void keys_enter_left_escape_tab(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_field, when_slot_second};
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "First", "/when", "/open");
    add_when(when_slot_second, "Second", "/other", "/open_two");
    ok_set_kids(ok_slot_root, kids, 2);
    jui_engine_frame(&ok_state.engine);
    ok_key_named(records_named_tab);
    uint32_t first_row = ok_state.engine.focus.row;
    ok_key_named(records_named_enter);
    ok_key_named(records_named_enter);
    CHECK(test, ok_data_flag("/open"));
    check_active(test, "20:00");
    ok_key_named(records_named_arrow_left);
    check_active(test, "2027-01-09");
    check_escape_and_tab(test, first_row);
}

static void finger_on_field_scrolls_page_not_times(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_extra};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t field = ok_node_of(ok_slot_field);
    uint32_t left = sdk_left(ok_state.engine.frame.point[field]) + sdk_width(ok_state.engine.frame.size[field]) / ok_halves;
    uint32_t top = sdk_top(ok_state.engine.frame.point[field]) + sdk_height(ok_state.engine.frame.size[field]) - ok_row_pad;
    ok_pointer(records_pointer_down, left, top, records_button_touch);
    ok_pointer(records_pointer_move, left, top - when_drag_step, records_button_touch);
    ok_pointer(records_pointer_move, left, top - when_drag_step * ok_halves, records_button_touch);
    ok_pointer(records_pointer_up, left, top - when_drag_end, records_button_touch);
    const JuiScroll *page = jui_frame_scroll_of(&ok_state.engine.frame, ok_node_of(ok_slot_root));
    CHECK(test, page != 0 && page->offset > 0);
}

static void wheel_on_days_scrolls_cut_panel_not_times(ctest_t *test) {
    ok_start(ok_width_narrow, ok_short_page, ok_scale_double);
    add_when(ok_slot_root, "Slot", "/when", "/open");
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t pane = ok_pane_of(ok_slot_root);
    const JuiA11yRow *time = ok_find_row("20:00");
    const JuiA11yRow *day = ok_find_row("2027-01-09");
    CHECK(test, time != 0 && day != 0);
    if (day == 0) {
        return;
    }
    ok_scroll_wheel(sdk_left(day->point) + ok_hit_inset, sdk_top(day->point) + ok_hit_inset, ok_wheel_step);
    jui_engine_frame(&ok_state.engine);
    const JuiScroll *panel = jui_frame_scroll_of(&ok_state.engine.frame, pane);
    CHECK(test, panel != 0 && panel->offset == ok_wheel_step);
    CHECK(test, ok_find_row("20:00") != 0);
}

static void scrolled_out_of_view_hides_overlay(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_extra, ok_slot_field};
    ok_start(ok_width_narrow, ok_short_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_tall_card(ok_slot_extra, ok_slot_card_text);
    add_when(ok_slot_field, "Slot", "/when", "/open");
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
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_set_kids(ok_slot_root, kids, 2);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
}

static void press_where_day_is_cut_off_misses_it(ctest_t *test) {
    open_above_short_field();
    const OkMirrorItem *cut = ok_mirror_named("2027-01-25");
    CHECK(test, cut != 0 && cut->height == 0);
    const JuiA11yRow *day = ok_find_row("2027-01-25");
    CHECK(test, day != 0);
    if (day != 0) {
        ok_click(sdk_left(day->point) + ok_hit_inset, sdk_top(day->point) + ok_hit_inset);
        CHECK(test, ok_data_is("/when", "2027-01-09T20:00"));
    }
}

static void finger_moves_days_under_standing_panel(ctest_t *test) {
    open_above_short_field();
    const OkMirrorItem *first = ok_mirror_named("2027-01-01");
    CHECK(test, first != 0 && first->height > 0);
    int32_t before = first != 0 ? first->top : 0;
    JuiRect box = ok_state.engine.frame.overlays[0].box;
    CHECK(test, panel_drawn_at(box));
    ok_drag_panel_up(0);
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    first = ok_mirror_named("2027-01-01");
    CHECK(test, first != 0 && first->top < before);
    JuiRect after = ok_state.engine.frame.overlays[0].box;
    CHECK(test, after.point == box.point && after.size == box.size && panel_drawn_at(box));
}

static void field_stays_seen_when_short_room(ctest_t *test) {
    uint32_t kids[3] = {ok_slot_extra, ok_slot_button, ok_slot_field};
    ok_start(ok_width_narrow, ok_width_narrow, ok_scale_double);
    ok_add_basic(ok_slot_root, "Column");
    ok_add_button(ok_slot_extra, ok_slot_card_text, "Top");
    ok_add_button(ok_slot_button, ok_slot_button_text, "Mid");
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_set_kids(ok_slot_root, kids, 3);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    JuiFrame *frame = &ok_state.engine.frame;
    uint32_t field = ok_node_of(ok_slot_field);
    JuiRect box = frame->overlays[0].box;
    uint32_t field_bottom = sdk_top(frame->point[field]) + sdk_height(frame->size[field]);
    CHECK(test, sdk_top(box.point) >= field_bottom || sdk_top(box.point) + sdk_height(box.size) <= sdk_top(frame->point[field]));
}

static uint64_t panel_picture(JuiRect box) {
    const JuiFrame *frame = &ok_state.engine.frame;
    uint64_t sum = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (sdk_top(draw->point) >= sdk_top(box.point)) {
            sum = sum * when_mix + draw->kind + ((uint64_t)draw->style << when_style_at) + ((uint64_t)draw->point << when_point_at) + draw->size;
        }
    }
    return sum;
}

static void open_on_wide_page(const char *least) {
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_prop_text(ok_when_min, least);
    uint32_t kid = ok_slot_field;
    ok_set_kids(ok_slot_root, &kid, 1);
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
}

static void pointer_on_field_lights_nothing_in_panel(ctest_t *test) {
    open_on_wide_page("2027-01-01");
    JuiRect box = ok_state.engine.frame.overlays[0].box;
    uint64_t rest = panel_picture(box);
    SdkPoint field = ok_state.engine.frame.point[ok_node_of(ok_slot_field)];
    ok_pointer(records_pointer_move, sdk_left(field) + ok_hit_inset, sdk_top(field) + ok_hit_inset, 0);
    CHECK_EQ_U64(test, panel_picture(box), rest);
}

static uint32_t cursor_over(const char *wanted) {
    const JuiA11yRow *row = ok_find_row(wanted);
    if (row == 0) {
        return UINT32_MAX;
    }
    ok_pointer(records_pointer_move, sdk_left(row->point) + ok_hit_inset, sdk_top(row->point) + ok_hit_inset, 0);
    return jui_engine_cursor(&ok_state.engine);
}

static void pointer_tells_which_day_can_be_pressed(ctest_t *test) {
    open_on_wide_page("2027-01-09");
    CHECK_EQ_U64(test, cursor_over("2027-01-15"), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_over("2027-01-05"), jui_cursor_default);
}

static void shift_tab_leaves_the_open_field(ctest_t *test) {
    uint32_t kids[2] = {ok_slot_field, ok_slot_after};
    ok_start(ok_width_wide, ok_tall_page, ok_scale_normal);
    ok_add_basic(ok_slot_root, "Column");
    add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_add_button(ok_slot_after, ok_slot_after_text, "below");
    ok_set_kids(ok_slot_root, kids, 2);
    jui_engine_frame(&ok_state.engine);
    ok_key_named(records_named_tab);
    uint32_t field_row = ok_state.engine.focus.row;
    ok_key_named(records_named_enter);
    CHECK(test, ok_data_flag("/open"));
    ok_key_back(records_named_tab);
    CHECK(test, ok_state.engine.focus.row != field_row && !ok_data_flag("/open"));
}

CTEST_SUITE("when_overlay",
            { "opening_moves_nothing_across_sizes", opening_moves_nothing_across_sizes },
            { "in_dialog_moves_nothing", in_dialog_moves_nothing },
            { "in_scrolled_card_moves_nothing", in_scrolled_card_moves_nothing },
            { "last_field_opens_upwards_and_fits", last_field_opens_upwards_and_fits },
            { "wide_side_by_side_narrow_below", wide_side_by_side_narrow_below },
            { "press_beside_and_over_button", press_beside_and_over_button },
            { "page_scroll_matches_select", page_scroll_matches_select },
            { "finger_scrolls_cut_panel_not_page", finger_scrolls_cut_panel_not_page },
            { "mirror_holds_days_and_times_once", mirror_holds_days_and_times_once },
            { "keys_enter_left_escape_tab", keys_enter_left_escape_tab },
            { "finger_on_field_scrolls_page_not_times", finger_on_field_scrolls_page_not_times },
            { "wheel_on_days_scrolls_cut_panel_not_times", wheel_on_days_scrolls_cut_panel_not_times },
            { "scrolled_out_of_view_hides_overlay", scrolled_out_of_view_hides_overlay },
            { "select_stays_when_scrolled_off", select_stays_when_scrolled_off },
            { "press_where_day_is_cut_off_misses_it", press_where_day_is_cut_off_misses_it },
            { "finger_moves_days_under_standing_panel", finger_moves_days_under_standing_panel },
            { "field_stays_seen_when_short_room", field_stays_seen_when_short_room },
            { "pointer_on_field_lights_nothing_in_panel", pointer_on_field_lights_nothing_in_panel },
            { "pointer_tells_which_day_can_be_pressed", pointer_tells_which_day_can_be_pressed },
            { "shift_tab_leaves_the_open_field", shift_tab_leaves_the_open_field })

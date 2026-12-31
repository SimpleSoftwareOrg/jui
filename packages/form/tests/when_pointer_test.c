#include "ctest/ctest.h"
#include "overlay_kit.h"
#include <string.h>

enum {
    when_mix = 31,
    when_style_at = 8,
    when_point_at = 16,
    when_form_kind = 6,
    when_form_label_width = 1,
    when_form_label = 68,
    when_tall = 2200,
    when_placeholder_slot = 8,
    when_disabled_slot = 10
};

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
    ok_add_when(ok_slot_field, "Slot", "/when", "/open");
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
    ok_add_when(ok_slot_field, "Slot", "/when", "/open");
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

static void a_limit_past_the_last_known_day_locks_nothing(ctest_t *test) {
    open_on_wide_page("2027-01-09");
    ok_prop_text(ok_when_max, "9999-12-31");
    jui_engine_frame(&ok_state.engine);
    CHECK_EQ_U64(test, cursor_over("2027-01-15"), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_over("2027-01-05"), jui_cursor_default);
}

static void a_value_past_the_last_known_day_stays_as_written(ctest_t *test) {
    open_on_wide_page("2027-01-09");
    ok_set_text("/when", "9999-12-31T20:00");
    jui_engine_frame(&ok_state.engine);
    ok_collect_mirror();
    const OkMirrorItem *field = ok_mirror_named("Slot");
    CHECK(test, field != 0 && strcmp(field->value, "9999-12-31T20:00") == 0);
}

static uint32_t baseline_height(void) {
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap) + sdk_token(sdk_token_control_height);
}

static uint32_t field_height_now(void) {
    return sdk_height(ok_state.engine.frame.size[ok_node_of(ok_slot_field)]);
}

static void add_root_when(void) {
    uint32_t form = ok_slot_inner, field = ok_slot_field;
    ok_add_basic(ok_slot_root, "Card");
    ok_add_form(ok_slot_inner, "Form", when_form_kind);
    ok_prop_num(when_form_label_width, when_form_label);
    ok_add_when(ok_slot_field, "Slot", "/when", "/open");
    ok_set_kids(ok_slot_inner, &field, 1);
    ok_set_kids(ok_slot_root, &form, 1);
}

static uint32_t closed_height(uint32_t width) {
    ok_start(width, ok_tall_page, ok_scale_double);
    add_root_when();
    jui_engine_frame(&ok_state.engine);
    return field_height_now();
}

static const JuiDraw *find_draw(const char *wanted) {
    const JuiFrame *frame = &ok_state.engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_text && ok_text_is(draw->text_offset, draw->text_length, wanted)) {
            return draw;
        }
    }
    return 0;
}

static void start_large_when(const char *value, bool time) {
    ok_start(ok_width_narrow, when_tall, ok_scale_double);
    add_root_when();
    if (!time) {
        ok_prop_bool(ok_when_time, false);
    }
    ok_set_text("/when", value);
    jui_engine_frame(&ok_state.engine);
}

static void open_large_when(void) {
    ok_start(ok_width_narrow, when_tall, ok_scale_double);
    add_root_when();
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
}

static uint32_t panel_top_below_field(void) {
    uint32_t field = ok_node_of(ok_slot_field);
    return sdk_top(ok_state.engine.frame.point[field]) + sdk_height(ok_state.engine.frame.size[field]) + sdk_token(sdk_token_gap);
}

static void large_field_is_one_line_higher(ctest_t *test) {
    uint32_t narrow = closed_height(ok_width_narrow);
    uint32_t wide = closed_height(ok_width_wide);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, wide, baseline_height());
    CHECK_EQ_U64(test, narrow, wide + line);
    (void)closed_height(ok_width_narrow);
    const JuiDraw *date = find_draw("Sat 9 Jan 2027,");
    const JuiDraw *time = find_draw("20:00");
    CHECK(test, date != 0 && time != 0);
    if (date != 0 && time != 0) {
        CHECK_EQ_U64(test, sdk_top(time->point), sdk_top(date->point) + line);
    }
}

static void large_panel_stands_below_higher_field_and_picks_day(ctest_t *test) {
    open_large_when();
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, field_height_now(), baseline_height() + line);
    CHECK_EQ_U64(test, ok_state.engine.frame.overlay_count, 1);
    JuiRect box = ok_state.engine.frame.overlays[0].box;
    CHECK_EQ_U64(test, sdk_top(box.point), panel_top_below_field());
    const JuiA11yRow *day = ok_find_row("2027-01-15");
    CHECK(test, day != 0);
    if (day != 0) {
        ok_click(sdk_left(day->point) + ok_hit_inset, sdk_top(day->point) + ok_hit_inset);
    }
    CHECK(test, ok_data_is("/when", "2027-01-15T20:00"));
    CHECK(test, ok_data_flag("/open"));
}

static void short_values_keep_one_line(ctest_t *test) {
    start_large_when("2027-01-09T20:00", false);
    uint32_t baseline = baseline_height();
    CHECK_EQ_U64(test, field_height_now(), baseline);
    start_large_when("", true);
    CHECK_EQ_U64(test, field_height_now(), baseline);
    start_large_when("not-a-moment", true);
    CHECK_EQ_U64(test, field_height_now(), baseline);
    start_large_when("2027-01-09", true);
    CHECK_EQ_U64(test, field_height_now(), baseline);
    start_large_when("", true);
    ok_prop_text(when_placeholder_slot, "Choose moment");
    jui_engine_frame(&ok_state.engine);
    CHECK_EQ_U64(test, field_height_now(), baseline);
    CHECK(test, find_draw("Choose moment") != 0);
}

static void disabled_large_field_keeps_two_lines(ctest_t *test) {
    start_large_when("2027-01-09T20:00", true);
    ok_prop_bool(when_disabled_slot, true);
    jui_engine_frame(&ok_state.engine);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, field_height_now(), baseline_height() + line);
    CHECK(test, find_draw("Sat 9 Jan 2027,") != 0);
    CHECK(test, find_draw("20:00") != 0);
}

static void open_panel_follows_longer_value(ctest_t *test) {
    ok_start(ok_width_narrow, when_tall, ok_scale_double);
    add_root_when();
    ok_set_text("/when", "2027-01-09");
    ok_set_bool("/open", true);
    jui_engine_frame(&ok_state.engine);
    uint32_t before = sdk_top(ok_state.engine.frame.overlays[0].box.point);
    ok_set_text("/when", "2027-01-09T20:00");
    jui_engine_frame(&ok_state.engine);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, field_height_now(), baseline_height() + line);
    CHECK_EQ_U64(test, sdk_top(ok_state.engine.frame.overlays[0].box.point), panel_top_below_field());
    CHECK_EQ_U64(test, sdk_top(ok_state.engine.frame.overlays[0].box.point), before + line);
}

static void large_reader_arrow_turns_month(ctest_t *test) {
    open_large_when();
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, field_height_now(), baseline_height() + line);
    const JuiA11yRow *next = ok_find_row("Next month");
    CHECK(test, next != 0);
    if (next == 0) {
        return;
    }
    ok_activate_row(next);
    CHECK(test, ok_find_row("2027-02-09") != 0);
    CHECK(test, ok_find_row("2027-01-09") == 0);
    CHECK(test, ok_data_is("/when", "2027-01-09T20:00"));
}

CTEST_SUITE("when_pointer",
            { "pointer_on_field_lights_nothing_in_panel", pointer_on_field_lights_nothing_in_panel },
            { "pointer_tells_which_day_can_be_pressed", pointer_tells_which_day_can_be_pressed },
            { "shift_tab_leaves_the_open_field", shift_tab_leaves_the_open_field },
            { "a_limit_past_the_last_known_day_locks_nothing", a_limit_past_the_last_known_day_locks_nothing },
            { "a_value_past_the_last_known_day_stays_as_written", a_value_past_the_last_known_day_stays_as_written },
            { "large_field_is_one_line_higher", large_field_is_one_line_higher },
            { "large_panel_stands_below_higher_field_and_picks_day", large_panel_stands_below_higher_field_and_picks_day },
            { "short_values_keep_one_line", short_values_keep_one_line },
            { "disabled_large_field_keeps_two_lines", disabled_large_field_keeps_two_lines },
            { "open_panel_follows_longer_value", open_panel_follows_longer_value },
            { "large_reader_arrow_turns_month", large_reader_arrow_turns_month })

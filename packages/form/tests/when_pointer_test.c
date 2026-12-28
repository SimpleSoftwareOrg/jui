#include "ctest/ctest.h"
#include "overlay_kit.h"
#include <string.h>

enum {
    when_mix = 31,
    when_style_at = 8,
    when_point_at = 16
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

CTEST_SUITE("when_pointer",
            { "pointer_on_field_lights_nothing_in_panel", pointer_on_field_lights_nothing_in_panel },
            { "pointer_tells_which_day_can_be_pressed", pointer_tells_which_day_can_be_pressed },
            { "shift_tab_leaves_the_open_field", shift_tab_leaves_the_open_field },
            { "a_limit_past_the_last_known_day_locks_nothing", a_limit_past_the_last_known_day_locks_nothing },
            { "a_value_past_the_last_known_day_stays_as_written", a_value_past_the_last_known_day_stays_as_written })

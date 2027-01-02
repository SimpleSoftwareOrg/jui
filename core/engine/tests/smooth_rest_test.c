#include <string.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "smooth.h"

enum { slot_body = 4, slot_row, slot_icon, us_per_ms = 1000, pan_dev = 60, pointer_left = 300, late_ticks = 12, ios_slop = 10 };

static int64_t place_now(void) {
    const JuiScroll *scroll = jui_frame_scroll_of(&smooth_engine.frame, kit_node_of(&smooth_engine, 0));
    return (int64_t)scroll->offset * smooth_scale + scroll->fine / jui_pointer_unit;
}

static void touch_at(uint32_t phase, SdkPoint point, uint64_t time) {
    RecordsPointer src = {.phase = phase, .pos_x = (int32_t)sdk_left(point) * jui_pointer_unit, .pos_y = (int32_t)sdk_top(point) * jui_pointer_unit,
                          .buttons = (uint32_t)records_button_touch | (phase == records_pointer_up ? 0u : 1u), .time = time};
    smooth_pointer(&src);
}

static uint64_t back_glide(uint32_t scale, uint32_t wheels) {
    smooth_page(scale);
    uint64_t now = smooth_flick(smooth_go_down(wheels), scale);
    for (uint32_t i = 0; i < 40 && smooth_fine() >= 0; i++) {
        now += 15900;
        kit_tick(&smooth_engine, now);
        smooth_draw();
    }
    return now;
}

static void check_kept(ctest_t *test, int64_t before) {
    int64_t moved = (place_now() - before) * smooth_way;
    CHECK(test, moved >= 0 && moved < (int64_t)smooth_scale);
}

static int64_t glide_with(ctest_t *test, bool back, uint32_t earlier) {
    static const uint32_t steps[] = {900, 700, 16000, 400, 15100, 8000};
    uint64_t now = back ? back_glide(scale_three, 40) : smooth_fine_glide(scale_three, 0);
    for (uint32_t i = 0; i < 60; i++) {
        now += steps[i % 6];
        (void)smooth_show(now);
        int64_t shown = place_now();
        if (earlier > 0) {
            (void)smooth_show(now - earlier);
            CHECK_EQ_I64(test, place_now(), shown);
        }
    }
    return place_now();
}

static void a_frame_with_an_earlier_time_moves_nothing(ctest_t *test) {
    static const uint32_t earlier[] = {300, 800, 3500, 40000};
    for (uint32_t back = 0; back < 2; back++) {
        int64_t place = glide_with(test, back != 0, 0);
        for (uint32_t i = 0; i < 4; i++) {
            CHECK_EQ_I64(test, glide_with(test, back != 0, earlier[i]), place);
        }
    }
}

static void a_clock_that_starts_anew_is_taken(ctest_t *test) {
    uint64_t now = smooth_fine_glide(scale_three, 0);
    int64_t before = place_now();
    (void)smooth_show(now - 200000);
    CHECK_EQ_U64(test, smooth_engine.clock, now - 200000);
    int64_t moved = place_now() - before;
    CHECK(test, moved > -8 * scale_three && moved < scale_three);
    int64_t last = place_now();
    for (uint64_t time = now - 190000; time < now + 100000; time += 10000) {
        (void)smooth_show(time);
        CHECK(test, place_now() >= last && place_now() < last + 100);
        last = place_now();
    }
}

static uint64_t pull(uint32_t scale, int32_t units, int32_t then) {
    smooth_page(scale);
    int32_t start = (int32_t)(drag_start_dev * scale / scale_three);
    uint64_t now = smooth_show(smooth_begin(start_time, start, pan_dev));
    int32_t place = (start - pan_dev) * jui_pointer_unit - units;
    smooth_touch(records_pointer_move, place, now);
    now = smooth_show(now);
    smooth_touch(records_pointer_move, place - then, now);
    now = smooth_show(now);
    smooth_touch(records_pointer_up, place - then, now + us_per_sec);
    return now + us_per_sec;
}

static void a_finger_that_lifts_leaves_the_picture_where_it_is_drawn(ctest_t *test) {
    static const int32_t moves[][3] = {{3, 186, -6}, {2, 120, -6}, {3, 4, 6}, {3, 10, -4}, {2, 124, 2}};
    for (uint32_t i = 0; i < sizeof moves / sizeof moves[0]; i++) {
        uint64_t now = pull((uint32_t)moves[i][0], moves[i][1], moves[i][2]);
        int64_t whole = (place_now() + 1) / moves[i][0];
        smooth_draw();
        CHECK_EQ_I64(test, place_now(), whole * moves[i][0]);
        (void)smooth_show(now);
        CHECK_EQ_I64(test, place_now(), whole * moves[i][0]);
        CHECK_EQ_I64(test, smooth_fine(), 0);
    }
}

static void a_finger_at_the_edge_that_does_not_move_drags_nothing(ctest_t *test) {
    uint64_t now = back_glide(scale_three, 3);
    CHECK(test, smooth_fine() < 0);
    int64_t before = place_now();
    SdkPoint edge = sdk_point(view_css_width * scale_three - 10, 0);
    touch_at(records_pointer_down, edge, now);
    now = smooth_show(now);
    CHECK(test, smooth_engine.drag.bar_hold);
    touch_at(records_pointer_move, edge, now);
    now = smooth_show(now);
    CHECK(test, smooth_engine.drag.bar_hold && !smooth_engine.drag.dragging);
    touch_at(records_pointer_move, sdk_point(sdk_left(edge), 2 * jui_scroll_slop), now);
    now = smooth_show(now);
    CHECK(test, !smooth_engine.drag.dragging);
    CHECK_EQ_I64(test, place_now(), before);
    touch_at(records_pointer_move, sdk_point(sdk_left(edge), scale_three * ios_slop + pan_dev), now);
    (void)smooth_show(now);
    CHECK(test, smooth_engine.drag.dragging);
    CHECK_EQ_I64(test, place_now(), before - pan_dev);
}

static void a_thumb_that_is_taken_leaves_no_step_back(ctest_t *test) {
    for (uint32_t back = 0; back < 2; back++) {
        uint64_t now = back != 0 ? back_glide(scale_three, 40) : smooth_fine_glide(scale_three, 0);
        int64_t before = place_now();
        CHECK(test, smooth_press_bar(now));
        (void)smooth_show(now + jui_scroll_bar_hold_us);
        CHECK(test, smooth_engine.drag.thumb);
        now = smooth_show(now + jui_scroll_bar_hold_us + us_per_ms);
        CHECK_EQ_I64(test, smooth_fine(), 0);
        check_kept(test, before);
    }
}

static SdkPoint middle_of(uint32_t row) {
    const JuiFrame *frame = &smooth_engine.frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        int64_t top = (int64_t)sdk_top(frame->point[node]) - jui_frame_content_shift(frame, node).down;
        if (frame->row[node] == row && top > view_css_height / 4 && top < view_css_height / 2) {
            return sdk_point(pointer_left, ((uint32_t)top + sdk_height(frame->size[node]) / 2) * smooth_scale);
        }
    }
    return 0;
}

static uint64_t glide_over(uint32_t slot, const char *type) {
    smooth_page(scale_three);
    kit_component(&smooth_engine, slot, "part", type);
    if (slot == slot_row) {
        kit_text(&smooth_engine, slot, "direction", "horizontal");
        kit_template(&smooth_engine, slot, slot_icon, "/items");
    } else {
        kit_number(&smooth_engine, slot, "max", 100);
        kit_bound(&smooth_engine, slot, "value", "/level");
        kit_data_number(&smooth_engine, "/level", 50);
    }
    uint64_t now = smooth_flick(smooth_show(start_time), scale_three);
    for (uint32_t i = 0; i < 40 && smooth_fine() == 0; i++) {
        now = smooth_show(now + 15900);
    }
    return now;
}

static void a_slider_that_takes_the_mouse_leaves_no_step_back(ctest_t *test) {
    uint64_t now = glide_over(slot_body, "Slider");
    int64_t before = place_now();
    SdkPoint point = middle_of(jui_component_row(&smooth_engine.tables, slot_body));
    CHECK(test, smooth_fine() != 0 && point != 0);
    RecordsPointer click = {.phase = records_pointer_down, .pos_x = (int32_t)sdk_left(point) * jui_pointer_unit,
                            .pos_y = (int32_t)sdk_top(point) * jui_pointer_unit, .buttons = 1u, .time = now};
    smooth_pointer(&click);
    CHECK(test, smooth_engine.press.captured && !smooth_engine.drag.pressed);
    now = smooth_show(now);
    (void)smooth_show(now);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    check_kept(test, before);
}

static const JuiScroll *across_now(void) {
    const JuiFrame *frame = &smooth_engine.frame;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (frame->scrolls[i].axis == sdk_axis_horizontal && frame->scrolls[i].offset > 0) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static void a_finger_on_another_list_leaves_no_step_back(ctest_t *test) {
    uint64_t now = glide_over(slot_row, "List");
    for (uint32_t i = 0; i < 600 && jui_engine_gliding(&smooth_engine); i++) {
        now = smooth_show(now);
    }
    SdkPoint point = middle_of(jui_component_row(&smooth_engine.tables, slot_row));
    touch_at(records_pointer_down, sdk_point(pointer_left + flick_moves * pan_dev, sdk_top(point)), now);
    for (uint32_t i = 1; i <= flick_moves; i++) {
        now = smooth_show(now);
        touch_at(records_pointer_move, sdk_point(pointer_left + flick_moves * pan_dev - i * pan_dev, sdk_top(point)), now);
    }
    touch_at(records_pointer_up, sdk_point(pointer_left, sdk_top(point)), now);
    for (uint32_t i = 0; i < 40 && smooth_fine() == 0; i++) {
        now = smooth_show(now + 15900);
    }
    const JuiScroll *scroll = across_now();
    CHECK(test, scroll != 0 && scroll->fine > 0);
    if (scroll == 0) {
        return;
    }
    uint32_t offset = scroll->offset;
    touch_at(records_pointer_down, sdk_point(sdk_left(point), sdk_top(point) - 2 * pan_dev), now);
    now = smooth_show(now);
    (void)smooth_show(now);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    CHECK_EQ_U64(test, across_now()->offset, offset + 1);
}

static void a_drag_ends_when_the_scale_changes(ctest_t *test) {
    for (uint32_t scale = 1; scale <= 2; scale++) {
        smooth_page(scale_three);
        uint64_t now = smooth_begin(start_time, drag_start_dev, pan_dev);
        for (uint32_t i = 1; i <= flick_moves; i++) {
            now = smooth_show(now);
            smooth_touch(records_pointer_move, (drag_start_dev - pan_dev) * jui_pointer_unit - (int32_t)i * 3000, now);
        }
        now = smooth_show(now);
        CHECK(test, smooth_fine() != 0 && smooth_engine.drag.dragging);
        int64_t offset = place_now() / scale_three;
        smooth_viewport(scale);
        smooth_draw();
        CHECK_EQ_I64(test, smooth_fine(), 0);
        smooth_touch(records_pointer_move, 400 * jui_pointer_unit, now);
        now = smooth_show(now);
        smooth_touch(records_pointer_up, 400 * jui_pointer_unit, now);
        for (uint32_t i = 0; i < late_ticks; i++) {
            now = smooth_show(now);
        }
        int64_t moved = place_now() / (int64_t)scale - offset;
        CHECK(test, !jui_engine_gliding(&smooth_engine) && moved >= 0 && moved <= 1);
    }
}

CTEST_SUITE("smooth_rest",
            { "a_frame_with_an_earlier_time_moves_nothing", a_frame_with_an_earlier_time_moves_nothing },
            { "a_clock_that_starts_anew_is_taken", a_clock_that_starts_anew_is_taken },
            { "a_finger_that_lifts_leaves_the_picture_where_it_is_drawn", a_finger_that_lifts_leaves_the_picture_where_it_is_drawn },
            { "a_finger_at_the_edge_that_does_not_move_drags_nothing", a_finger_at_the_edge_that_does_not_move_drags_nothing },
            { "a_thumb_that_is_taken_leaves_no_step_back", a_thumb_that_is_taken_leaves_no_step_back },
            { "a_slider_that_takes_the_mouse_leaves_no_step_back", a_slider_that_takes_the_mouse_leaves_no_step_back },
            { "a_finger_on_another_list_leaves_no_step_back", a_finger_on_another_list_leaves_no_step_back },
            { "a_drag_ends_when_the_scale_changes", a_drag_ends_when_the_scale_changes })

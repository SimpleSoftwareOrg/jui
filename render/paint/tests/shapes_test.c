#include <string.h>

#include "ctest/ctest.h"
#include "render/paint/paint.h"

enum { capacity = 64, side = 400, unit = paint_scale_unit, double_scale = 240, quarter = sdk_path_unit };

static const uint32_t orange = 0xfa8c16ffu;

static JuiFrame frame;
static struct render_instance storage[capacity];
static struct render_list list;
static const struct render_surface surface = {side, side, side, side};

static void paint_at(int32_t scale) {
    render_list_reset(&list, storage, capacity, &surface);
    struct paint_target target = {{.list = &list, .atlas = NULL}, {NULL, NULL, NULL, NULL}, scale, {NULL, 0}, 0, 0, 0, false};
    paint_frame(&target, &frame);
}

static void add_shape(uint32_t kind, JuiRect rect, uint32_t style, uint32_t span) {
    frame.draws[frame.draw_count++] = (JuiDraw){kind, rect.point, rect.size, style, span >> sdk_pack_shift, span & sdk_pack_mask, 0, 0};
}

static void a_line(void) {
    memset(&frame, 0, sizeof frame);
    frame.points[0] = sdk_point(10 * quarter, 50 * quarter);
    frame.points[1] = sdk_point(50 * quarter, 10 * quarter + 2);
    frame.points[2] = sdk_point(90 * quarter, 30 * quarter);
    frame.point_count = 3;
}

static void a_stroke_reads_quarter_pixels_and_its_pen(ctest_t *test) {
    a_line();
    uint32_t pen = 8 | sdk_cap_round << sdk_pen_cap_shift | 4u << sdk_pen_dash_shift | 2u << sdk_pen_gap_shift;
    add_shape(jui_draw_stroke, (JuiRect){0, pen}, orange, sdk_point(0, 3));
    paint_at(unit);
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, storage[0].params[0] == (float)render_kind_segment && storage[0].params[1] == 1.0f);
    CHECK(test, storage[0].extra[0] == 10.0f && storage[0].extra[1] == 50.0f && storage[0].extra[3] == 10.5f);
    CHECK(test, storage[0].radii[2] == 4.0f && storage[0].radii[3] == 2.0f);
    CHECK_EQ_U64(test, storage[0].fill[0], 0xfa);
    paint_at(double_scale);
    CHECK(test, storage[1].extra[2] == 180.0f && storage[0].params[1] == 2.0f);
}

static void spans_outside_the_pool_draw_nothing(ctest_t *test) {
    a_line();
    add_shape(jui_draw_stroke, (JuiRect){0, quarter}, orange, sdk_point(2, 5));
    add_shape(jui_draw_fill, (JuiRect){0, 0}, orange, sdk_point(jui_point_cap + 1, 1));
    paint_at(unit);
    CHECK_EQ_U64(test, list.count, 0);
}

static void an_area_fades_toward_its_baseline(ctest_t *test) {
    a_line();
    add_shape(jui_draw_area, (JuiRect){0, 60 * quarter | 0x40u << sdk_area_fade_shift}, orange, sdk_point(0, 3));
    paint_at(unit);
    CHECK(test, list.count >= 2);
    CHECK(test, storage[0].params[0] == (float)render_kind_trapezoid);
    CHECK_EQ_U64(test, storage[0].fill[3], 0xff);
    CHECK_EQ_U64(test, storage[0].edge[3], 0x40);
    CHECK(test, storage[0].radii[1] == 10.5f && storage[0].radii[3] == 60.0f);
}

static void an_arc_turns_in_sdk_units(ctest_t *test) {
    memset(&frame, 0, sizeof frame);
    JuiRect rect = {sdk_point(100 * quarter, 80 * quarter), sdk_point(40 * quarter, 20 * quarter)};
    frame.draws[frame.draw_count++] = (JuiDraw){jui_draw_arc, rect.point, rect.size, orange, sdk_point(0, sdk_turn_whole / 2), 0, 0, 0};
    paint_at(unit);
    CHECK_EQ_U64(test, list.count, 1);
    CHECK(test, storage[0].extra[0] == 100.0f && storage[0].extra[2] == 40.0f && storage[0].extra[3] == 20.0f);
    CHECK(test, storage[0].radii[1] == 2.0f);
}

static void layered_draws_come_last_and_unclipped(ctest_t *test) {
    a_line();
    frame.clips[0] = (JuiRect){sdk_point(0, 0), sdk_size(20, 20)};
    frame.clip_count = 1;
    frame.nodes = 1;
    frame.inner[0] = 1;
    add_shape(jui_draw_fill, (JuiRect){0, 0}, orange, sdk_point(0, 3));
    frame.draws[0].clip = jui_clip_layer;
    add_shape(jui_draw_rect, (JuiRect){sdk_point(0, 0), sdk_size(40, 40)}, sdk_box_card, sdk_point(0, 0));
    frame.draws[1].clip = 1;
    paint_at(unit);
    CHECK(test, list.count > 1);
    CHECK(test, storage[0].params[0] == (float)render_kind_box && storage[0].clip[2] == 20.0f);
    CHECK(test, storage[1].params[0] == (float)render_kind_trapezoid && storage[1].clip[2] == (float)side);
}

static void two_fill_points_paint_the_rectangle_they_span(ctest_t *test) {
    a_line();
    add_shape(jui_draw_fill, (JuiRect){0, 0}, orange, sdk_point(1, 2));
    paint_at(unit);
    CHECK_EQ_U64(test, list.count, 1);
    CHECK(test, storage[0].params[0] == (float)render_kind_box && storage[0].fill[0] == 0xfa);
    CHECK(test, storage[0].rect[0] == 50.0f && storage[0].rect[1] == 10.5f && storage[0].rect[2] == 40.0f && storage[0].rect[3] == 19.5f);
}

CTEST_SUITE("paint_shapes",
            {"a_stroke_reads_quarter_pixels_and_its_pen", a_stroke_reads_quarter_pixels_and_its_pen},
            {"spans_outside_the_pool_draw_nothing", spans_outside_the_pool_draw_nothing},
            {"an_area_fades_toward_its_baseline", an_area_fades_toward_its_baseline},
            {"an_arc_turns_in_sdk_units", an_arc_turns_in_sdk_units},
            {"layered_draws_come_last_and_unclipped", layered_draws_come_last_and_unclipped},
            {"two_fill_points_paint_the_rectangle_they_span", two_fill_points_paint_the_rectangle_they_span})

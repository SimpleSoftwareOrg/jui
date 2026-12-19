#include <string.h>

#include "ctest/ctest.h"
#include "render/render.h"

static struct render_instance storage[64];
static const struct render_surface surface = {200, 100, 64, 64};
static const struct render_colour blue = {22, 119, 255, 255};

static struct render_list fresh_list(uint32_t capacity) {
    struct render_list list;
    render_list_reset(&list, storage, capacity, &surface);
    return list;
}

static struct render_point spot(int32_t left, int32_t top) {
    struct render_point point = {left * 64, top * 64};
    return point;
}

static void a_polyline_is_one_segment_per_edge_with_joints(ctest_t *test) {
    struct render_list list = fresh_list(64);
    const struct render_point points[] = {spot(10, 10), spot(50, 10), spot(50, 50)};
    struct render_path path = {points, 3, false, NULL, {0, 0}};
    struct render_stroke_style style = {64 * 4, 0, 0, 0, render_cap_round, render_join_bevel, blue};
    CHECK(test, render_list_stroke(&list, &path, &style));
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, storage[0].params[0] == 4.0f && storage[0].params[1] == 2.0f);
    CHECK_EQ_U64(test, (uint32_t)storage[0].params[2], render_cap_round | render_join_bevel << 2 | render_code_end_joint);
    CHECK_EQ_U64(test, (uint32_t)storage[1].params[2], render_cap_round | render_join_bevel << 2 | render_code_start_joint);
    CHECK(test, storage[1].params[3] == 40.0f && storage[0].radii[1] == storage[1].radii[0]);
}

static void a_closed_path_joins_its_ends_and_skips_repeats(ctest_t *test) {
    struct render_list list = fresh_list(64);
    const struct render_point points[] = {spot(10, 10), spot(50, 10), spot(50, 10), spot(30, 40)};
    struct render_path path = {points, 4, true, NULL, {0, 0}};
    struct render_stroke_style style = {64 * 2, 64 * 3, 64 * 2, 0, render_cap_butt, render_join_miter, blue};
    CHECK(test, render_list_stroke(&list, &path, &style));
    CHECK_EQ_U64(test, list.count, 3);
    CHECK(test, ((uint32_t)storage[0].params[2] & render_code_start_joint) != 0);
    CHECK(test, storage[0].radii[2] == 3.0f && storage[0].radii[3] == 2.0f);
}

static void an_even_odd_star_splits_at_crossings(ctest_t *test) {
    struct render_list list = fresh_list(64);
    const struct render_point star[] = {spot(40, 8), spot(52, 48), spot(16, 22), spot(64, 22), spot(28, 48)};
    struct render_path path = {star, 5, true, NULL, {0, 0}};
    struct render_paint paint = render_paint_solid(blue);
    CHECK(test, render_list_fill(&list, &path, &paint));
    CHECK(test, list.count > 8);
    for (uint32_t index = 0; index < list.count; index++) {
        CHECK(test, storage[index].params[0] == 5.0f && storage[index].params[2] > storage[index].params[1]);
    }
}

static void a_fill_refuses_more_points_than_it_holds(ctest_t *test) {
    struct render_list list = fresh_list(64);
    static struct render_point points[render_fill_points + 1];
    for (uint32_t index = 0; index <= render_fill_points; index++) {
        points[index] = spot((int32_t)index, (int32_t)(index % 2) * 10);
    }
    struct render_path path = {points, render_fill_points + 1, true, NULL, {0, 0}};
    struct render_paint paint = render_paint_solid(blue);
    CHECK(test, !render_list_fill(&list, &path, &paint));
    CHECK_EQ_U64(test, list.refused, 1);
}

static void an_area_splits_where_the_line_crosses_the_baseline(ctest_t *test) {
    struct render_list list = fresh_list(64);
    const struct render_point line[] = {spot(0, 20), spot(40, 60), spot(80, 50)};
    struct render_path path = {line, 3, false, NULL, {0, 0}};
    struct render_paint paint = render_paint_solid(blue);
    CHECK(test, render_list_area(&list, &path, 64 * 40, &paint));
    CHECK_EQ_U64(test, list.count, 3);
    CHECK(test, storage[0].params[2] == 20.0f && storage[1].params[1] == 20.0f);
    CHECK(test, storage[0].params[3] == (float)render_code_left_side && storage[2].params[3] == (float)render_code_right_side);
    CHECK(test, storage[1].extra[0] == 40.0f && storage[1].extra[3] == 60.0f);
}

static void arcs_keep_their_part_and_skip_empty_sweeps(ctest_t *test) {
    struct render_list list = fresh_list(64);
    struct render_arc_style style = {spot(50, 50), 64 * 20, 64 * 10, 0, render_turn * 3 / 4, blue};
    CHECK(test, render_list_arc(&list, &style));
    style.sweep = render_turn;
    CHECK(test, render_list_arc(&list, &style));
    style.sweep = 0;
    CHECK(test, render_list_arc(&list, &style));
    CHECK_EQ_U64(test, list.count, 2);
    CHECK(test, storage[0].radii[2] == (float)render_code_part_reflex);
    CHECK(test, storage[1].radii[2] == (float)render_code_part_whole);
}

static void an_arc_carries_its_ring_and_directions(ctest_t *test) {
    struct render_list list = fresh_list(64);
    struct render_arc_style style = {spot(50, 50), 64 * 20, 64 * 10, 0, render_turn * 3 / 4, blue};
    CHECK(test, render_list_arc(&list, &style));
    CHECK(test, storage[0].radii[0] == 0.0f);
    CHECK(test, storage[0].radii[1] > 2.99f);
    CHECK(test, storage[0].radii[1] < 3.01f);
    CHECK(test, storage[0].extra[2] == 20.0f);
    CHECK(test, storage[0].extra[3] == 10.0f);
}

static void a_layer_escapes_the_clip_and_pops_back(ctest_t *test) {
    struct render_list list = fresh_list(64);
    struct render_area window = {64 * 10, 64 * 10, 64 * 50, 64 * 30};
    struct render_area inner = {64 * 40, 64 * 0, 64 * 50, 64 * 20};
    CHECK(test, render_list_push_clip(&list, &window));
    CHECK(test, render_list_push_clip(&list, &inner));
    const float met[4] = {40.0f, 10.0f, 60.0f, 20.0f};
    CHECK_EQ_U64(test, memcmp(list.clip, met, sizeof met), 0);
    render_list_clip(&list, NULL);
    CHECK_EQ_U64(test, memcmp(list.clip, met, sizeof met), 0);
    CHECK(test, render_list_push_layer(&list));
    const float whole[4] = {0.0f, 0.0f, 200.0f, 100.0f};
    CHECK_EQ_U64(test, memcmp(list.clip, whole, sizeof whole), 0);
    render_list_pop_clip(&list);
    render_list_pop_clip(&list);
    const float outer[4] = {10.0f, 10.0f, 60.0f, 40.0f};
    CHECK_EQ_U64(test, memcmp(list.clip, outer, sizeof outer), 0);
    render_list_pop_clip(&list);
    render_list_pop_clip(&list);
    CHECK_EQ_U64(test, list.depth, 0);
    CHECK_EQ_U64(test, memcmp(list.clip, whole, sizeof whole), 0);
}

static void the_clip_stack_refuses_past_its_depth(ctest_t *test) {
    struct render_list list = fresh_list(64);
    for (uint32_t level = 0; level < render_clip_depth; level++) {
        CHECK(test, render_list_push_layer(&list));
    }
    CHECK(test, !render_list_push_layer(&list));
    CHECK_EQ_U64(test, list.refused, 1);
}

static void scrim_and_elevation_cover_what_they_should(ctest_t *test) {
    struct render_list list = fresh_list(64);
    render_list_shift(&list, 64 * 5, 64 * 7);
    struct render_area card = {64 * 20, 64 * 20, 64 * 40, 64 * 30};
    CHECK(test, render_list_scrim(&list, (struct render_colour){0, 0, 0, 115}));
    CHECK(test, storage[0].rect[0] == 0.0f && storage[0].rect[1] == 0.0f && storage[0].rect[2] == 200.0f);
    struct render_elevation_style lifted = {64 * 8, 64 * 12, blue};
    CHECK(test, render_list_elevation(&list, &card, &lifted));
    CHECK_EQ_U64(test, list.count, 3);
    CHECK(test, storage[1].params[2] == 12.0f && storage[1].fill[3] == 127);
    CHECK(test, storage[2].params[2] == 6.0f && storage[2].extra[1] == 33.0f);
}

CTEST_SUITE("render_shapes",
            { "a_polyline_is_one_segment_per_edge_with_joints", a_polyline_is_one_segment_per_edge_with_joints },
            { "a_closed_path_joins_its_ends_and_skips_repeats", a_closed_path_joins_its_ends_and_skips_repeats },
            { "an_even_odd_star_splits_at_crossings", an_even_odd_star_splits_at_crossings },
            { "a_fill_refuses_more_points_than_it_holds", a_fill_refuses_more_points_than_it_holds },
            { "an_area_splits_where_the_line_crosses_the_baseline", an_area_splits_where_the_line_crosses_the_baseline },
            { "arcs_keep_their_part_and_skip_empty_sweeps", arcs_keep_their_part_and_skip_empty_sweeps },
            { "an_arc_carries_its_ring_and_directions", an_arc_carries_its_ring_and_directions },
            { "a_layer_escapes_the_clip_and_pops_back", a_layer_escapes_the_clip_and_pops_back },
            { "the_clip_stack_refuses_past_its_depth", the_clip_stack_refuses_past_its_depth },
            { "scrim_and_elevation_cover_what_they_should", scrim_and_elevation_cover_what_they_should })

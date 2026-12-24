#include "ctest/ctest.h"
#include "render/render.h"

static struct render_instance storage[4];
static const struct render_surface surface = {200, 100, 64, 32};
static const struct render_colour blue = {22, 119, 255, 255};
static const struct render_colour grey = {217, 217, 217, 255};

static struct render_list fresh_list(uint32_t capacity) {
    struct render_list list;
    render_list_reset(&list, storage, capacity, &surface);
    return list;
}

static void box_converts_subpixels_to_pixels(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {640, 320, 96, 64 * 20};
    struct render_box_style style = {{64, 128, 0, 32}, 64, blue, grey};
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK_EQ_U64(test, list.count, 1);
    CHECK(test, storage[0].rect[0] == 10.0f && storage[0].rect[1] == 5.0f && storage[0].rect[2] == 1.5f && storage[0].rect[3] == 20.0f);
    CHECK(test, storage[0].params[0] == 0.0f && storage[0].params[1] == 1.0f);
    CHECK(test, storage[0].edge[2] == 217 && storage[0].fill[2] == 255);
}

static void radii_clamp_to_half_the_shorter_side(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 64 * 40, 64 * 10};
    struct render_box_style style = {{64 * 30, -64, 64 * 2, 64 * 5}, 0, blue, grey};
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK(test, storage[0].radii[0] == 5.0f && storage[0].radii[1] == 0.0f && storage[0].radii[2] == 2.0f && storage[0].radii[3] == 5.0f);
}

static void box_without_border_uses_fill_as_edge(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 640, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK_EQ_MEM(test, storage[0].edge, 4, storage[0].fill, 4);
}

static void full_list_counts_what_comes_after(ctest_t *test) {
    struct render_list list = fresh_list(1);
    struct render_area area = {0, 0, 640, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK_EQ_U64(test, list.refused, 1);
    CHECK_EQ_U64(test, list.count, 1);
    CHECK_EQ_U64(test, list.total, 2);
    CHECK_EQ_U64(test, render_list_after(&list), 1);
}

static void window_keeps_only_its_own_instances(ctest_t *test) {
    struct render_list list = fresh_list(2);
    render_list_window(&list, 1);
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    for (int32_t index = 0; index < 4; index++) {
        struct render_area area = {index * 64, 0, 64, 64};
        CHECK(test, render_list_box(&list, &area, &style));
    }
    CHECK_EQ_U64(test, list.count, 2);
    CHECK_EQ_U64(test, list.total, 4);
    CHECK_EQ_U64(test, render_list_after(&list), 1);
    CHECK(test, storage[0].rect[0] == 1.0f && storage[1].rect[0] == 2.0f);
}

static void window_past_the_end_stores_nothing(ctest_t *test) {
    struct render_list list = fresh_list(2);
    render_list_window(&list, 3);
    struct render_area area = {0, 0, 64, 64};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK_EQ_U64(test, list.count, 0);
    CHECK_EQ_U64(test, list.total, 1);
    CHECK_EQ_U64(test, render_list_after(&list), 0);
}

static void empty_area_adds_nothing(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 0, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    CHECK(test, !render_list_box(&list, &area, &style));
    CHECK_EQ_U64(test, list.count, 0);
    CHECK_EQ_U64(test, list.refused, 0);
}

static void clip_applies_until_reset(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area window = {64, 128, 640, 320};
    struct render_area area = {0, 0, 640, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    render_list_clip(&list, &window);
    CHECK(test, render_list_box(&list, &area, &style));
    render_list_clip(&list, NULL);
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK(test, storage[0].clip[0] == 1.0f && storage[0].clip[1] == 2.0f && storage[0].clip[2] == 11.0f && storage[0].clip[3] == 7.0f);
    CHECK(test, storage[1].clip[2] == 200.0f && storage[1].clip[3] == 100.0f);
}

static void shift_moves_quads_but_not_the_clip(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area window = {0, 640, 6400, 1280};
    struct render_area area = {640, 640, 640, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    render_list_clip(&list, &window);
    render_list_shift(&list, 64, -320);
    CHECK(test, render_list_box(&list, &area, &style));
    render_list_shift(&list, 0, 0);
    CHECK(test, render_list_box(&list, &area, &style));
    CHECK(test, storage[0].rect[0] == 11.0f && storage[0].rect[1] == 5.0f && storage[0].rect[2] == 10.0f);
    CHECK(test, storage[0].clip[1] == 10.0f && storage[0].clip[3] == 30.0f);
    CHECK(test, storage[1].rect[0] == 10.0f && storage[1].rect[1] == 10.0f);
    render_list_reset(&list, storage, 4, &surface);
    CHECK_EQ_U64(test, (uint64_t)list.shift_left, 0);
    CHECK_EQ_U64(test, (uint64_t)list.shift_top, 0);
}

static bool letter(struct render_list *list, int32_t left) {
    struct render_area area = {left, 0, 640, 640};
    return render_list_glyph(list, &area, &(struct render_glyph_style){{0, 0, 8, 8}, 64, blue});
}

static void a_letter_wholly_beside_the_clip_is_left_out(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {640, 0, 640, 640};
    render_list_clip(&list, &area);
    CHECK(test, !letter(&list, 0));
    CHECK(test, letter(&list, 1));
    CHECK(test, letter(&list, 1279));
    CHECK(test, !letter(&list, 1280));
    render_list_shift(&list, 1, 0);
    CHECK(test, letter(&list, 0));
    CHECK_EQ_U64(test, list.total, 3);
}

static void a_box_beside_the_clip_is_kept_for_its_smooth_edge(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area clip = {640, 0, 640, 640};
    struct render_area area = {0, 0, 640, 640};
    render_list_clip(&list, &clip);
    CHECK(test, render_list_box(&list, &area, &(struct render_box_style){{0, 0, 0, 0}, 0, blue, grey}));
}

static void meet_is_the_overlap_or_empty(ctest_t *test) {
    struct render_area outer = {0, 0, 640, 640};
    struct render_area inner = {320, -64, 640, 320};
    struct render_area meet = render_area_meet(&outer, &inner);
    CHECK_EQ_U64(test, (uint64_t)meet.left, 320);
    CHECK_EQ_U64(test, (uint64_t)meet.top, 0);
    CHECK_EQ_U64(test, (uint64_t)meet.width, 320);
    CHECK_EQ_U64(test, (uint64_t)meet.height, 256);
    struct render_area apart = {1280, 0, 64, 64};
    struct render_area none = render_area_meet(&outer, &apart);
    CHECK_EQ_U64(test, (uint64_t)none.width, 0);
    CHECK_EQ_U64(test, (uint64_t)none.height, 64);
}

static void shadow_widens_the_quad_and_keeps_the_shape(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {640, 640, 1280, 640};
    struct render_shadow_style style = {128, 128, grey};
    CHECK(test, render_list_shadow(&list, &area, &style));
    CHECK(test, storage[0].rect[0] == 3.0f && storage[0].rect[2] == 34.0f);
    CHECK(test, storage[0].extra[0] == 10.0f && storage[0].extra[2] == 20.0f);
    CHECK(test, storage[0].params[0] == 1.0f && storage[0].params[2] == 2.0f && storage[0].radii[3] == 2.0f);
}

static void shadow_without_blur_is_a_box(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 640, 640};
    struct render_shadow_style style = {64, 0, grey};
    CHECK(test, render_list_shadow(&list, &area, &style));
    CHECK(test, storage[0].params[0] == 0.0f && storage[0].radii[0] == 1.0f);
}

static void glyph_maps_texels_to_uv(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 640, 640};
    struct render_glyph_style style = {{16, 8, 16, 8}, 256, blue};
    CHECK(test, render_list_glyph(&list, &area, &style));
    CHECK(test, storage[0].extra[0] == 0.25f && storage[0].extra[1] == 0.25f && storage[0].extra[2] == 0.5f && storage[0].extra[3] == 0.5f);
    CHECK(test, storage[0].params[0] == 2.0f && storage[0].params[2] == 4.0f);
}

static void glyph_needs_an_atlas(ctest_t *test) {
    struct render_list list;
    struct render_surface bare = {200, 100, 0, 0};
    render_list_reset(&list, storage, 4, &bare);
    struct render_area area = {0, 0, 640, 640};
    struct render_glyph_style style = {{0, 0, 1, 1}, 64, blue};
    CHECK(test, !render_list_glyph(&list, &area, &style));
    CHECK_EQ_U64(test, list.count, 0);
}

static void image_maps_texels_and_opacity(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {640, 640, 1280, 640};
    struct render_image_style style = {3, {16, 8, 32, 16}, {64 * 30, 0, 0, 0}, 128};
    CHECK(test, render_list_image(&list, &area, &style));
    CHECK(test, storage[0].params[0] == 3.0f && storage[0].params[render_param_picture] == 3.0f);
    const float expected[4] = {0.25f, 0.25f, 0.75f, 0.75f};
    uint32_t matching = 0;
    for (uint32_t index = 0; index < 4; index++) {
        matching += storage[0].extra[index] == expected[index] ? 1 : 0;
    }
    CHECK_EQ_U64(test, matching, 4);
    CHECK(test, storage[0].radii[0] == 5.0f && storage[0].radii[1] == 0.0f);
    CHECK(test, storage[0].fill[0] == 255 && storage[0].fill[3] == 128);
}

static void image_needs_an_atlas(ctest_t *test) {
    struct render_area area = {640, 640, 1280, 640};
    struct render_image_style style = {0, {16, 8, 32, 16}, {0, 0, 0, 0}, 255};
    struct render_list bare;
    const struct render_surface no_atlas = {200, 100, 0, 0};
    render_list_reset(&bare, storage, 4, &no_atlas);
    CHECK(test, !render_list_image(&bare, &area, &style));
}

static void digest_follows_content(ctest_t *test) {
    struct render_list list = fresh_list(4);
    struct render_area area = {0, 0, 640, 640};
    struct render_box_style style = {{0, 0, 0, 0}, 0, blue, grey};
    uint64_t empty = render_list_digest(&list);
    CHECK(test, render_list_box(&list, &area, &style));
    uint64_t one = render_list_digest(&list);
    CHECK(test, empty != one);
    CHECK_EQ_U64(test, empty, 14695981039346656037u);
    CHECK_EQ_U64(test, render_digest(14695981039346656037u, (const uint8_t *)"a", 1), 0xaf63dc4c8601ec8cu);
}

CTEST_SUITE("render_list",
            { "box_converts_subpixels_to_pixels", box_converts_subpixels_to_pixels },
            { "radii_clamp_to_half_the_shorter_side", radii_clamp_to_half_the_shorter_side },
            { "box_without_border_uses_fill_as_edge", box_without_border_uses_fill_as_edge },
            { "full_list_counts_what_comes_after", full_list_counts_what_comes_after },
            { "window_keeps_only_its_own_instances", window_keeps_only_its_own_instances },
            { "window_past_the_end_stores_nothing", window_past_the_end_stores_nothing },
            { "empty_area_adds_nothing", empty_area_adds_nothing },
            { "clip_applies_until_reset", clip_applies_until_reset },
            { "shift_moves_quads_but_not_the_clip", shift_moves_quads_but_not_the_clip },
            { "a_letter_wholly_beside_the_clip_is_left_out", a_letter_wholly_beside_the_clip_is_left_out },
            { "a_box_beside_the_clip_is_kept_for_its_smooth_edge", a_box_beside_the_clip_is_kept_for_its_smooth_edge },
            { "meet_is_the_overlap_or_empty", meet_is_the_overlap_or_empty },
            { "shadow_widens_the_quad_and_keeps_the_shape", shadow_widens_the_quad_and_keeps_the_shape },
            { "shadow_without_blur_is_a_box", shadow_without_blur_is_a_box },
            { "glyph_maps_texels_to_uv", glyph_maps_texels_to_uv },
            { "glyph_needs_an_atlas", glyph_needs_an_atlas },
            { "image_maps_texels_and_opacity", image_maps_texels_and_opacity },
            { "image_needs_an_atlas", image_needs_an_atlas },
            { "digest_follows_content", digest_follows_content })

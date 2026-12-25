#include <string.h>

#include "ctest/ctest.h"
#include "render/shade/shade.h"

enum { corner_side = 24, corner_radius = 8 };

static int near(float value, float expected, float tolerance) {
    float difference = value - expected;
    return difference <= tolerance && difference >= -tolerance;
}

static void exponential_matches_known_values(ctest_t *test) {
    CHECK(test, near(shade_exponential(0.0f), 1.0f, 1e-7f));
    CHECK(test, near(shade_exponential(-1.0f), 0.36787944f, 1e-7f));
    CHECK(test, near(shade_exponential(-4.5f), 0.011108996f, 3e-9f));
    CHECK(test, near(shade_exponential(2.0f), 7.3890561f, 1e-5f));
    CHECK(test, shade_exponential(-100.0f) == 0.0f);
}

static void error_function_is_odd_and_bounded(ctest_t *test) {
    CHECK(test, shade_error_function(0.0f) == 0.0f);
    CHECK(test, near(shade_error_function(0.5f), 0.52049988f, 2e-7f));
    CHECK(test, near(shade_error_function(-0.5f), -0.52049988f, 2e-7f));
    CHECK(test, near(shade_error_function(3.0f), 0.99997791f, 2e-7f));
}

static void coverage_is_a_one_pixel_ramp(ctest_t *test) {
    CHECK(test, shade_coverage(-1.0f) == 1.0f);
    CHECK(test, shade_coverage(0.0f) == 0.5f);
    CHECK(test, shade_coverage(0.25f) == 0.25f);
    CHECK(test, shade_coverage(2.0f) == 0.0f);
}

static void rounded_rect_distance_picks_the_quadrant_radius(ctest_t *test) {
    static const float radii[4] = {0.0f, 4.0f, 8.0f, 2.0f};
    struct shade_point half_size = {10.0f, 10.0f};
    CHECK(test, near(shade_rounded_rect_distance((struct shade_point){-10.0f, -10.0f}, half_size, radii), 0.0f, 1e-6f));
    CHECK(test, near(shade_rounded_rect_distance((struct shade_point){10.0f, 10.0f}, half_size, radii), 3.3137085f, 1e-5f));
    CHECK(test, near(shade_rounded_rect_distance((struct shade_point){0.0f, 0.0f}, half_size, radii), -10.0f, 1e-6f));
    CHECK(test, near(shade_rounded_rect_distance((struct shade_point){12.0f, 0.0f}, half_size, radii), 2.0f, 1e-6f));
}

static void shadow_is_full_inside_and_half_on_a_straight_edge(ctest_t *test) {
    struct shade_point half_size = {50.0f, 50.0f};
    CHECK(test, near(shade_shadow_coverage((struct shade_point){0.0f, 0.0f}, half_size, 0.0f, 2.0f), 1.0f, 3e-3f));
    CHECK(test, near(shade_shadow_coverage((struct shade_point){50.0f, 0.0f}, half_size, 0.0f, 2.0f), 0.5f, 3e-3f));
    CHECK(test, shade_shadow_coverage((struct shade_point){0.0f, 70.0f}, half_size, 0.0f, 2.0f) == 0.0f);
}

static const uint8_t two_texels[8] = {0, 0, 0, 255, 255, 255, 255, 255};

static void glyph_distance_filters_between_texels(ctest_t *test) {
    struct render_atlas atlas = {two_texels, 2, 1};
    CHECK(test, near(shade_glyph_distance(&atlas, (struct shade_point){0.25f, 0.5f}), 0.0f, 1e-6f));
    CHECK(test, near(shade_glyph_distance(&atlas, (struct shade_point){0.5f, 0.5f}), 0.5f, 1e-6f));
    CHECK(test, near(shade_glyph_distance(&atlas, (struct shade_point){1.0f, 0.5f}), 1.0f, 1e-6f));
    CHECK(test, shade_glyph_distance(NULL, (struct shade_point){0.5f, 0.5f}) == 0.0f);
}

static void glyph_distance_takes_the_median(ctest_t *test) {
    static const uint8_t texel[4] = {255, 0, 51, 255};
    struct render_atlas atlas = {texel, 1, 1};
    CHECK(test, near(shade_glyph_distance(&atlas, (struct shade_point){0.5f, 0.5f}), 0.2f, 1e-6f));
}

enum { placed_atlas_side = 512, placed_glyph_side = 8, placed_samples = 17, placed_positions = 5 };

static uint8_t placed_texels[(size_t)placed_atlas_side * placed_atlas_side * 4];

struct atlas_place {
    uint32_t left;
    uint32_t top;
};

static void stamp_glyph(uint32_t left, uint32_t top) {
    for (uint32_t row = 0; row < placed_glyph_side; row++) {
        for (uint32_t column = 0; column < placed_glyph_side; column++) {
            uint8_t *texel = &placed_texels[((size_t)(top + row) * placed_atlas_side + left + column) * 4];
            texel[0] = (uint8_t)(column * 32 + row * 4);
            texel[1] = (uint8_t)(row * 32 + column * 4);
            texel[2] = (uint8_t)(24 + column * 24 + row * 8);
            texel[3] = 255;
        }
    }
}

static float interior_fraction(uint32_t step) {
    float inside = 0.5f + (float)(placed_glyph_side - 1) * ((float)step + 0.5f) / (float)placed_samples;
    return inside / (float)placed_glyph_side;
}

static struct shade_point placed_point(struct atlas_place place, uint32_t column, uint32_t row) {
    float scale = 1.0f / (float)placed_atlas_side;
    float fraction_across = interior_fraction(column);
    float fraction_down = interior_fraction(row);
    float left = (float)place.left * scale;
    float right = (float)(place.left + placed_glyph_side) * scale;
    float top = (float)place.top * scale;
    float bottom = (float)(place.top + placed_glyph_side) * scale;
    return (struct shade_point){left * (1.0f - fraction_across) + right * fraction_across, top * (1.0f - fraction_down) + bottom * fraction_down};
}

static uint32_t glyph_mismatches_at(const struct render_atlas *atlas, struct atlas_place first, struct atlas_place other) {
    uint32_t mismatches = 0;
    for (uint32_t row = 0; row < placed_samples; row++) {
        for (uint32_t column = 0; column < placed_samples; column++) {
            float reference = shade_glyph_distance(atlas, placed_point(first, column, row));
            float candidate = shade_glyph_distance(atlas, placed_point(other, column, row));
            mismatches += reference == candidate ? 0u : 1u;
        }
    }
    return mismatches;
}

static void glyph_distance_is_stable_across_atlas_positions(ctest_t *test) {
    static const struct atlas_place places[placed_positions] = {{1, 1}, {17, 5}, {137, 211}, {311, 103}, {503, 499}};
    struct render_atlas atlas = {placed_texels, placed_atlas_side, placed_atlas_side};
    for (uint32_t index = 0; index < placed_positions; index++) {
        stamp_glyph(places[index].left, places[index].top);
    }
    for (uint32_t index = 1; index < placed_positions; index++) {
        CHECK_EQ_U64(test, glyph_mismatches_at(&atlas, places[0], places[index]), 0);
    }
}

static void instance_outside_its_clip_is_transparent(ctest_t *test) {
    struct render_instance instance = {{0.0f, 0.0f, 10.0f, 10.0f}, {0}, {0}, {0}, {0.0f, 0.0f, 5.0f, 10.0f}, {255, 0, 0, 255}, {255, 0, 0, 255}};
    float colour[4];
    shade_instance(&instance, NULL, (struct shade_point){2.5f, 5.5f}, colour);
    CHECK(test, colour[0] == 1.0f && colour[3] == 1.0f);
    shade_instance(&instance, NULL, (struct shade_point){7.5f, 5.5f}, colour);
    CHECK(test, colour[0] == 0.0f && colour[3] == 0.0f);
}

static void border_band_takes_the_edge_colour(ctest_t *test) {
    struct render_instance instance = {{0.0f, 0.0f, 10.0f, 10.0f}, {0},           {0.0f, 2.0f, 0.0f, 0.0f}, {0}, {0.0f, 0.0f, 10.0f, 10.0f},
                                       {255, 255, 255, 255},       {0, 0, 255, 255}};
    float colour[4];
    shade_instance(&instance, NULL, (struct shade_point){0.5f, 5.5f}, colour);
    CHECK(test, colour[0] == 0.0f && colour[2] == 1.0f);
    shade_instance(&instance, NULL, (struct shade_point){5.5f, 5.5f}, colour);
    CHECK(test, colour[0] == 1.0f && colour[2] == 1.0f);
}

static struct render_instance rounded_box(void) {
    return (struct render_instance){.rect = {0.0f, 0.0f, corner_side, corner_side},
                                    .radii = {corner_radius, corner_radius, corner_radius, corner_radius},
                                    .params = {0.0f, 1.0f, 0.0f, 0.0f},
                                    .clip = {0.0f, 0.0f, corner_side, corner_side},
                                    .fill = {255, 255, 255, 255},
                                    .edge = {0, 0, 0, 24}};
}

static struct shade_point corner_pixel(uint32_t index) {
    return (struct shade_point){(float)(index % corner_side) + 0.5f, (float)(index / corner_side) + 0.5f};
}

static float extreme_of(const struct render_instance *instance, float page, bool darkest) {
    float extreme = page;
    for (uint32_t index = 0; index < corner_side * corner_side; index++) {
        float colour[4];
        shade_instance(instance, NULL, corner_pixel(index), colour);
        float seen = colour[0] + page * (1.0f - colour[3]);
        extreme = (seen < extreme) == darkest ? seen : extreme;
    }
    return extreme;
}

static void a_see_through_border_is_the_darkest_pixel_of_a_box_on_white(ctest_t *test) {
    struct render_instance instance = rounded_box();
    CHECK(test, near(extreme_of(&instance, 1.0f, true), 1.0f - 24.0f / 255.0f, 1e-5f));
}

static void a_see_through_border_is_the_lightest_pixel_of_a_box_on_black(ctest_t *test) {
    struct render_instance instance = rounded_box();
    memset(instance.edge, 255, 3);
    memset(instance.fill, 20, 3);
    CHECK(test, near(extreme_of(&instance, 0.0f, false), 24.0f / 255.0f, 1e-5f));
}

static void a_ring_around_nothing_keeps_its_colour(ctest_t *test) {
    struct render_instance instance = rounded_box();
    memset(instance.fill, 0, sizeof instance.fill);
    memset(instance.edge, 255, sizeof instance.edge);
    instance.edge[1] = 51;
    uint32_t wrong = 0;
    for (uint32_t index = 0; index < corner_side * corner_side; index++) {
        float colour[4];
        shade_instance(&instance, NULL, corner_pixel(index), colour);
        wrong += near(colour[0], colour[3], 1e-5f) && near(colour[1], colour[3] * 0.2f, 1e-5f) ? 0 : 1;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static const uint8_t image_texels[8] = {200, 100, 50, 255, 0, 0, 128, 128};

static void image_samples_premultiplied_texels(ctest_t *test) {
    struct render_atlas atlas = {image_texels, 2, 1};
    struct render_instance instance = {{0.0f, 0.0f, 10.0f, 10.0f}, {0}, {3.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f},
                                       {0.0f, 0.0f, 10.0f, 10.0f}, {255, 255, 255, 255},      {255, 255, 255, 255}};
    float colour[4];
    shade_instance(&instance, &atlas, (struct shade_point){0.5f, 5.5f}, colour);
    CHECK(test, near(colour[0], 200.0f / 255.0f, 1e-6f) && near(colour[1], 100.0f / 255.0f, 1e-6f) && near(colour[3], 1.0f, 1e-6f));
    shade_instance(&instance, &atlas, (struct shade_point){9.5f, 5.5f}, colour);
    CHECK(test, near(colour[2], 128.0f / 255.0f, 1e-6f) && near(colour[3], 128.0f / 255.0f, 1e-6f) && colour[0] == 0.0f);
    instance.fill[3] = 51;
    shade_instance(&instance, &atlas, (struct shade_point){0.5f, 5.5f}, colour);
    CHECK(test, near(colour[3], 0.2f, 1e-6f));
}

static void image_corners_are_rounded(ctest_t *test) {
    struct render_atlas atlas = {image_texels, 2, 1};
    struct render_instance instance = {{0.0f, 0.0f, 10.0f, 10.0f}, {4.0f, 4.0f, 4.0f, 4.0f}, {3.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 1.0f},
                                       {0.0f, 0.0f, 10.0f, 10.0f}, {255, 255, 255, 255},     {255, 255, 255, 255}};
    float colour[4];
    shade_instance(&instance, &atlas, (struct shade_point){0.5f, 0.5f}, colour);
    CHECK(test, colour[3] == 0.0f);
    shade_instance(&instance, &atlas, (struct shade_point){0.5f, 5.5f}, colour);
    CHECK(test, near(colour[3], 1.0f, 1e-6f));
}

CTEST_SUITE("render_shade",
            { "exponential_matches_known_values", exponential_matches_known_values },
            { "error_function_is_odd_and_bounded", error_function_is_odd_and_bounded },
            { "coverage_is_a_one_pixel_ramp", coverage_is_a_one_pixel_ramp },
            { "rounded_rect_distance_picks_the_quadrant_radius", rounded_rect_distance_picks_the_quadrant_radius },
            { "shadow_is_full_inside_and_half_on_a_straight_edge", shadow_is_full_inside_and_half_on_a_straight_edge },
            { "glyph_distance_filters_between_texels", glyph_distance_filters_between_texels },
            { "glyph_distance_takes_the_median", glyph_distance_takes_the_median },
            { "glyph_distance_is_stable_across_atlas_positions", glyph_distance_is_stable_across_atlas_positions },
            { "instance_outside_its_clip_is_transparent", instance_outside_its_clip_is_transparent },
            { "border_band_takes_the_edge_colour", border_band_takes_the_edge_colour },
            { "a_see_through_border_is_the_darkest_pixel_of_a_box_on_white", a_see_through_border_is_the_darkest_pixel_of_a_box_on_white },
            { "a_see_through_border_is_the_lightest_pixel_of_a_box_on_black", a_see_through_border_is_the_lightest_pixel_of_a_box_on_black },
            { "a_ring_around_nothing_keeps_its_colour", a_ring_around_nothing_keeps_its_colour },
            { "image_samples_premultiplied_texels", image_samples_premultiplied_texels },
            { "image_corners_are_rounded", image_corners_are_rounded })

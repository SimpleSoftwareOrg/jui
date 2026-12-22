#include <string.h>

#include "ctest/ctest.h"
#include "text/msdf/msdf.h"

enum {
    small_side = 16,
    medium_side = 32,
    circle_side = 40,
    circle_arcs = 8,
    max_pixels = circle_side * circle_side * msdf_channels,
};

static struct msdf_shape shape;
static struct msdf_tile tile;
static uint8_t pixels[max_pixels];
static uint8_t pixels_copy[max_pixels];
static float field_copy[msdf_texel_capacity * msdf_channels];

static void square(double size) {
    struct msdf_point origin = {4.0, 4.0};
    msdf_shape_reset(&shape, 1.0, origin);
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){size, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){size, size});
    msdf_shape_line(&shape, (struct msdf_point){0.0, size});
}

static void add_circle(double centre_x, double centre_y, double radius) {
    static const double tangent = 0.41421356237309505;
    static const double diag = 0.7071067811865476;
    static const struct msdf_point unit_ring[circle_arcs] = {
        {1.0, 0.0}, {diag, diag}, {0.0, 1.0}, {-diag, diag}, {-1.0, 0.0}, {-diag, -diag}, {0.0, -1.0}, {diag, -diag},
    };
    static const struct msdf_point unit_ctrl[circle_arcs] = {
        {1.0, tangent}, {tangent, 1.0}, {-tangent, 1.0}, {-1.0, tangent},
        {-1.0, -tangent}, {-tangent, -1.0}, {tangent, -1.0}, {1.0, -tangent},
    };
    msdf_shape_move(&shape, (struct msdf_point){centre_x + radius, centre_y});
    for (int32_t i = 0; i < circle_arcs; i++) {
        struct msdf_point ctrl = {centre_x + radius * unit_ctrl[i].horizontal, centre_y + radius * unit_ctrl[i].vertical};
        struct msdf_point end = {centre_x + radius * unit_ring[(i + 1) % circle_arcs].horizontal,
                                 centre_y + radius * unit_ring[(i + 1) % circle_arcs].vertical};
        msdf_shape_quad(&shape, ctrl, end);
    }
}

static void build_mixed_glyph(void) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){6.0, 6.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_quad(&shape, (struct msdf_point){10.0, 2.0}, (struct msdf_point){20.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){20.0, 20.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 20.0});
}

static uint8_t median_u8(const uint8_t *texel) {
    uint8_t low = texel[0] < texel[1] ? texel[0] : texel[1];
    uint8_t high = texel[0] > texel[1] ? texel[0] : texel[1];
    uint8_t middle = high < texel[2] ? high : texel[2];
    return low > middle ? low : middle;
}

static uint8_t median_at(int32_t column, int32_t row) {
    return median_u8(pixels + (row * small_side + column) * msdf_channels);
}

static float median_of_three(float first, float second, float third) {
    float low = first < second ? first : second;
    float high = first > second ? first : second;
    float middle = high < third ? high : third;
    return low > middle ? low : middle;
}

static float field_median_at(int32_t column, int32_t row) {
    const float *texel = tile.field + (row * tile.width + column) * msdf_channels;
    return median_of_three(texel[0], texel[1], texel[2]);
}

static double distance_at(int32_t column, int32_t row) {
    return ((double)field_median_at(column, row) - 0.5) * tile.range;
}

static bool near(double actual, double expected, double tolerance) {
    return __builtin_fabs(actual - expected) < tolerance;
}

static int32_t count_bits(int32_t mask) {
    return (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1);
}

static void floor_and_whole_round_down(ctest_t *test) {
    CHECK(test, msdf_floor(2.5) == 2.0 && msdf_floor(-2.5) == -3.0 && msdf_floor(3.0) == 3.0);
    CHECK(test, msdf_ceiling(2.25) == 3.0 && msdf_ceiling(-2.25) == -2.0);
    CHECK(test, msdf_whole(7.9) == 7 && msdf_whole(-0.5) == -1);
}

static void square_is_inside_at_the_centre(ctest_t *test) {
    square(8.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    CHECK(test, median_at(8, 8) > 200);
    CHECK(test, median_at(0, 0) < 30);
    CHECK(test, median_at(4, 8) > 100 && median_at(4, 8) < 160);
}

static void too_large_a_tile_is_refused(ctest_t *test) {
    square(8.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = 100;
    tile.height = 100;
    CHECK(test, !msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
}

static void invalid_tile_dimensions_refused(ctest_t *test) {
    square(8.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = 0;
    tile.height = 8;
    CHECK(test, !msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    tile.width = 8;
    tile.height = -1;
    CHECK(test, !msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
}

static void too_many_segments_overflow(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    for (int32_t index = 0; index < msdf_segment_capacity + 4; index++) {
        msdf_shape_line(&shape, (struct msdf_point){(double)(index % 2), (double)index});
    }
    CHECK(test, !msdf_shape_finish(&shape));
}

static void square_distances_within_tolerance(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){8.0, 8.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){16.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){16.0, 16.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 16.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = medium_side;
    tile.height = medium_side;
    tile.range = 8.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, medium_side * msdf_channels));
    CHECK(test, near(distance_at(16, 16), 4.0, 0.05));
    CHECK(test, near(distance_at(10, 16), 2.5, 0.1));
    CHECK(test, near(distance_at(5, 16), -2.5, 0.1));
    CHECK(test, near(distance_at(8, 16), 0.5, 0.1));
    CHECK(test, near(distance_at(5, 5), -2.5, 0.15));
}

static void circle_distances_within_tolerance(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    add_circle(20.0, 20.0, 10.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = circle_side;
    tile.height = circle_side;
    tile.range = 8.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, circle_side * msdf_channels));
    double diag_expected = 10.0 - __builtin_elementwise_sqrt(9.5 * 9.5 + 9.5 * 9.5);
    CHECK(test, near(distance_at(20, 20), 4.0, 0.05));
    CHECK(test, near(distance_at(28, 20), 1.5, 0.25));
    CHECK(test, near(distance_at(32, 20), -2.5, 0.25));
    CHECK(test, near(distance_at(29, 29), diag_expected, 0.25));
}

static void sharp_corner_has_two_channels(ctest_t *test) {
    square(10.0);
    CHECK(test, msdf_shape_finish(&shape));
    CHECK_EQ_I64(test, shape.segment_count, 4);
    for (int32_t i = 0; i < shape.segment_count; i++) {
        int32_t prev = shape.segments[i].previous;
        CHECK(test, shape.segments[i].corner);
        CHECK(test, count_bits(shape.segments[i].colour) >= 2);
        CHECK(test, shape.segments[i].colour != shape.segments[prev].colour);
    }
}

static void teardrop_splits_and_colours_single_corner(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    msdf_shape_move(&shape, (struct msdf_point){2.0, 2.0});
    msdf_shape_quad(&shape, (struct msdf_point){14.0, 2.0}, (struct msdf_point){14.0, 8.0});
    msdf_shape_quad(&shape, (struct msdf_point){14.0, 14.0}, (struct msdf_point){2.0, 2.0});
    CHECK(test, msdf_shape_finish(&shape));
    CHECK_EQ_I64(test, shape.segment_count, 6);
    CHECK(test, shape.segments[0].colour != shape.segments[5].colour);
    CHECK(test, count_bits(shape.segments[0].colour) >= 2);
    CHECK(test, count_bits(shape.segments[5].colour) >= 2);
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
}

static void teardrop_many_segments_colours_without_split(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    msdf_shape_move(&shape, (struct msdf_point){2.0, 2.0});
    msdf_shape_quad(&shape, (struct msdf_point){6.0, 2.0}, (struct msdf_point){10.0, 6.0});
    msdf_shape_quad(&shape, (struct msdf_point){14.0, 10.0}, (struct msdf_point){10.0, 14.0});
    msdf_shape_quad(&shape, (struct msdf_point){6.0, 14.0}, (struct msdf_point){4.0, 10.0});
    msdf_shape_quad(&shape, (struct msdf_point){2.0, 6.0}, (struct msdf_point){2.0, 2.0});
    CHECK(test, msdf_shape_finish(&shape));
    CHECK_EQ_I64(test, shape.segment_count, 4);
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
}

static void smooth_circle_has_no_corners(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    add_circle(16.0, 16.0, 8.0);
    CHECK(test, msdf_shape_finish(&shape));
    CHECK_EQ_I64(test, shape.segment_count, circle_arcs);
    for (int32_t i = 0; i < shape.segment_count; i++) {
        CHECK(test, !shape.segments[i].corner);
    }
}

static void build_slot_shape(void) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    msdf_shape_move(&shape, (struct msdf_point){2.0, 2.0});
    msdf_shape_line(&shape, (struct msdf_point){14.0, 2.0});
    msdf_shape_line(&shape, (struct msdf_point){14.0, 14.0});
    msdf_shape_line(&shape, (struct msdf_point){2.0, 14.0});
    msdf_shape_line(&shape, (struct msdf_point){2.0, 11.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 11.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 7.0});
    msdf_shape_line(&shape, (struct msdf_point){2.0, 7.0});
}

static float reconstructed_median_at_probe(void) {
    const float *lower = tile.field + (8 * small_side + 3) * msdf_channels;
    const float *upper = tile.field + (9 * small_side + 3) * msdf_channels;
    float sample[msdf_channels];
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        sample[channel] = lower[channel] * 0.9f + upper[channel] * 0.1f;
    }
    return median_of_three(sample[0], sample[1], sample[2]);
}

static void error_correction_removes_interpolation_artifact(ctest_t *test) {
    build_slot_shape();
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    CHECK(test, near((double)reconstructed_median_at_probe(), 0.125, 0.01));
}

static void identical_glyph_is_bit_identical(ctest_t *test) {
    size_t pixel_bytes = (size_t)(medium_side * medium_side * msdf_channels);
    size_t field_bytes = pixel_bytes * sizeof(float);
    build_mixed_glyph();
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = medium_side;
    tile.height = medium_side;
    tile.range = 6.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, medium_side * msdf_channels));
    memcpy(field_copy, tile.field, field_bytes);
    build_mixed_glyph();
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = medium_side;
    tile.height = medium_side;
    tile.range = 6.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels_copy, medium_side * msdf_channels));
    CHECK_EQ_MEM(test, pixels, pixel_bytes, pixels_copy, pixel_bytes);
    CHECK_EQ_MEM(test, tile.field, field_bytes, field_copy, field_bytes);
}

static void contour_with_hole_marks_inner_outside(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){2.0, 2.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){12.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){12.0, 12.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 12.0});
    msdf_shape_move(&shape, (struct msdf_point){4.0, 4.0});
    msdf_shape_line(&shape, (struct msdf_point){4.0, 8.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 8.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 4.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    CHECK(test, median_at(8, 8) < 120);
    CHECK(test, median_at(4, 8) > 150);
}

static void edge_signs_resolve_from_geometry(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){3.25, 3.25});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){9.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){9.0, 9.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 9.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 8.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    CHECK(test, near(distance_at(8, 8), 3.75, 0.05));
    CHECK(test, near(distance_at(3, 8), 0.25, 0.05));
    CHECK(test, near(distance_at(2, 8), -0.75, 0.05));
    CHECK(test, near(distance_at(8, 3), 0.25, 0.05));
    CHECK(test, near(distance_at(8, 2), -0.75, 0.05));
}

static void ambiguous_edge_texel_resolves_by_neighbour_votes(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.5, 0.5});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){9.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){9.0, 9.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 9.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 8.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    const float *texel = tile.field + 1 * msdf_channels;
    int32_t zeros = 0;
    bool has_inside = false;
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        zeros += near(texel[channel], 0.5, 0.001) ? 1 : 0;
        has_inside = has_inside || near(texel[channel], 0.625, 0.001);
    }
    CHECK(test, near(field_median_at(1, 0), 0.5, 0.001));
    CHECK_EQ_I64(test, zeros, 2);
    CHECK(test, has_inside);
}

static bool corner_channels_match(const float *texel) {
    int32_t lower = 0;
    int32_t upper = 0;
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        lower += near(texel[channel], 0.4375, 0.001) ? 1 : 0;
        upper += near(texel[channel], 0.5625, 0.001) ? 1 : 0;
    }
    return lower == 2 && upper == 1;
}

static void corner_channels_differ_with_true_median(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){8.0, 8.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){16.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){16.0, 16.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 16.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = medium_side;
    tile.height = medium_side;
    tile.range = 8.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, medium_side * msdf_channels));
    const float *left = tile.field + (8 * medium_side + 7) * msdf_channels;
    const float *below = tile.field + (7 * medium_side + 8) * msdf_channels;
    CHECK(test, corner_channels_match(left));
    CHECK(test, corner_channels_match(below));
    CHECK(test, near(distance_at(7, 8), -0.5, 0.02));
    CHECK(test, near(distance_at(8, 7), -0.5, 0.02));
}

static uint32_t packed_pixel_at(int32_t output_row, int32_t column) {
    const uint8_t *texel = pixels + (output_row * tile.width + column) * msdf_channels;
    return (uint32_t)texel[0] << 16 | (uint32_t)texel[1] << 8 | (uint32_t)texel[2];
}

static void pixels_follow_field_with_rows_flipped(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){4.0, 1.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){8.0, 8.0});
    msdf_shape_line(&shape, (struct msdf_point){0.0, 8.0});
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = small_side;
    tile.height = small_side;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, small_side * msdf_channels));
    CHECK_EQ_U64(test, packed_pixel_at(15, 0), 0x006000u);
    CHECK_EQ_U64(test, packed_pixel_at(0, 0), 0x000000u);
    CHECK_EQ_U64(test, packed_pixel_at(11, 4), 0x9fff9fu);
    CHECK_EQ_U64(test, packed_pixel_at(11, 8), 0xffffffu);
    CHECK_EQ_U64(test, packed_pixel_at(11, 12), 0x60ff60u);
    CHECK_EQ_U64(test, packed_pixel_at(7, 8), 0x9f9fffu);
    CHECK_EQ_U64(test, packed_pixel_at(3, 8), 0x0000ffu);
    CHECK_EQ_U64(test, packed_pixel_at(5, 4), 0x20209fu);
}

CTEST_SUITE("msdf",
            { "floor_and_whole_round_down", floor_and_whole_round_down },
            { "square_is_inside_at_the_centre", square_is_inside_at_the_centre },
            { "too_large_a_tile_is_refused", too_large_a_tile_is_refused },
            { "invalid_tile_dimensions_refused", invalid_tile_dimensions_refused },
            { "too_many_segments_overflow", too_many_segments_overflow },
            { "square_distances_within_tolerance", square_distances_within_tolerance },
            { "circle_distances_within_tolerance", circle_distances_within_tolerance },
            { "sharp_corner_has_two_channels", sharp_corner_has_two_channels },
            { "teardrop_splits_and_colours_single_corner", teardrop_splits_and_colours_single_corner },
            { "teardrop_many_segments_colours_without_split", teardrop_many_segments_colours_without_split },
            { "smooth_circle_has_no_corners", smooth_circle_has_no_corners },
            { "error_correction_removes_interpolation_artifact", error_correction_removes_interpolation_artifact },
            { "identical_glyph_is_bit_identical", identical_glyph_is_bit_identical },
            { "contour_with_hole_marks_inner_outside", contour_with_hole_marks_inner_outside },
            { "edge_signs_resolve_from_geometry", edge_signs_resolve_from_geometry },
            { "ambiguous_edge_texel_resolves_by_neighbour_votes", ambiguous_edge_texel_resolves_by_neighbour_votes },
            { "corner_channels_differ_with_true_median", corner_channels_differ_with_true_median },
            { "pixels_follow_field_with_rows_flipped", pixels_follow_field_with_rows_flipped })

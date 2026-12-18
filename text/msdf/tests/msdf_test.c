#include "ctest/ctest.h"
#include "text/msdf/msdf.h"

static struct msdf_shape shape;
static struct msdf_tile tile;
static uint8_t pixels[16 * 16 * 3];

static void square(double size) {
    struct msdf_point origin = {4.0, 4.0};
    msdf_shape_reset(&shape, 1.0, origin);
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){size, 0.0});
    msdf_shape_line(&shape, (struct msdf_point){size, size});
    msdf_shape_line(&shape, (struct msdf_point){0.0, size});
}

static uint8_t median_at(int32_t column, int32_t row) {
    const uint8_t *texel = pixels + (row * 16 + column) * 3;
    uint8_t low = texel[0] < texel[1] ? texel[0] : texel[1];
    uint8_t high = texel[0] > texel[1] ? texel[0] : texel[1];
    uint8_t middle = high < texel[2] ? high : texel[2];
    return low > middle ? low : middle;
}

static void floor_and_whole_round_down(ctest_t *test) {
    CHECK(test, msdf_floor(2.5) == 2.0 && msdf_floor(-2.5) == -3.0 && msdf_floor(3.0) == 3.0);
    CHECK(test, msdf_ceiling(2.25) == 3.0 && msdf_ceiling(-2.25) == -2.0);
    CHECK(test, msdf_whole(7.9) == 7 && msdf_whole(-0.5) == -1);
}

static void square_is_inside_at_the_centre(ctest_t *test) {
    square(8.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = 16;
    tile.height = 16;
    tile.range = 4.0;
    CHECK(test, msdf_generate(&shape, &tile, pixels, 16 * 3));
    CHECK(test, median_at(8, 8) > 200);
    CHECK(test, median_at(0, 0) < 30);
    CHECK(test, median_at(4, 8) > 100 && median_at(4, 8) < 160);
}

static void too_large_a_tile_is_refused(ctest_t *test) {
    square(8.0);
    CHECK(test, msdf_shape_finish(&shape));
    tile.width = 100;
    tile.height = 100;
    CHECK(test, !msdf_generate(&shape, &tile, pixels, 16 * 3));
}

static void too_many_segments_overflow(ctest_t *test) {
    msdf_shape_reset(&shape, 1.0, (struct msdf_point){0.0, 0.0});
    msdf_shape_move(&shape, (struct msdf_point){0.0, 0.0});
    for (int32_t index = 0; index < msdf_segment_capacity + 4; index++) {
        msdf_shape_line(&shape, (struct msdf_point){(double)(index % 2), (double)index});
    }
    CHECK(test, !msdf_shape_finish(&shape));
}

CTEST_SUITE("msdf",
            { "floor_and_whole_round_down", floor_and_whole_round_down },
            { "square_is_inside_at_the_centre", square_is_inside_at_the_centre },
            { "too_large_a_tile_is_refused", too_large_a_tile_is_refused },
            { "too_many_segments_overflow", too_many_segments_overflow })

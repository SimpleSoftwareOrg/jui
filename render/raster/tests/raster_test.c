#include "ctest/ctest.h"
#include "render/raster/raster.h"

static struct render_instance storage[8];
static uint8_t pixels[16 * 8 * 4];
static const struct render_colour red = {255, 0, 0, 255};
static const struct render_colour half_blue = {0, 0, 255, 128};

static struct render_list fresh_list(void) {
    static const struct render_surface surface = {16, 8, 0, 0};
    struct render_list list;
    render_list_reset(&list, storage, 8, &surface);
    return list;
}

static const uint8_t *pixel_at(uint32_t across, uint32_t down) {
    return &pixels[(down * 16 + across) * 4];
}

static void opaque_box_covers_whole_pixels(ctest_t *test) {
    struct render_list list = fresh_list();
    struct render_area area = {64 * 2, 64 * 1, 64 * 4, 64 * 3};
    struct render_box_style style = {{0, 0, 0, 0}, 0, red, red};
    CHECK(test, render_list_box(&list, &area, &style));
    struct raster_rows rows = {pixels, 16, 0, 8};
    raster_rows(&list, NULL, &rows);
    CHECK(test, pixel_at(2, 1)[0] == 255 && pixel_at(2, 1)[3] == 255);
    CHECK(test, pixel_at(5, 3)[0] == 255);
    CHECK(test, pixel_at(6, 3)[0] == 0 && pixel_at(1, 1)[3] == 0 && pixel_at(2, 4)[3] == 0);
}

static void half_pixel_edge_gets_half_coverage(ctest_t *test) {
    struct render_list list = fresh_list();
    struct render_area area = {64 * 2 + 32, 0, 64 * 4, 64 * 8};
    struct render_box_style style = {{0, 0, 0, 0}, 0, red, red};
    CHECK(test, render_list_box(&list, &area, &style));
    struct raster_rows rows = {pixels, 16, 0, 8};
    raster_rows(&list, NULL, &rows);
    CHECK_EQ_U64(test, pixel_at(2, 4)[3], 128);
    CHECK_EQ_U64(test, pixel_at(3, 4)[3], 255);
    CHECK_EQ_U64(test, pixel_at(6, 4)[3], 128);
}

static void translucent_box_blends_over_the_one_below(ctest_t *test) {
    struct render_list list = fresh_list();
    struct render_area area = {0, 0, 64 * 16, 64 * 8};
    struct render_box_style under = {{0, 0, 0, 0}, 0, red, red};
    struct render_box_style over = {{0, 0, 0, 0}, 0, half_blue, half_blue};
    CHECK(test, render_list_box(&list, &area, &under) && render_list_box(&list, &area, &over));
    struct raster_rows rows = {pixels, 16, 0, 8};
    raster_rows(&list, NULL, &rows);
    CHECK_EQ_U64(test, pixel_at(7, 3)[0], 127);
    CHECK_EQ_U64(test, pixel_at(7, 3)[2], 128);
    CHECK_EQ_U64(test, pixel_at(7, 3)[3], 255);
}

static void strip_draws_only_its_rows(ctest_t *test) {
    struct render_list list = fresh_list();
    struct render_area area = {0, 0, 64 * 16, 64 * 8};
    struct render_box_style style = {{0, 0, 0, 0}, 0, red, red};
    CHECK(test, render_list_box(&list, &area, &style));
    struct raster_rows rows = {pixels, 16, 6, 2};
    raster_rows(&list, NULL, &rows);
    CHECK_EQ_U64(test, pixels[0], 255);
    CHECK_EQ_U64(test, pixels[16 * 2 * 4 - 4], 255);
}

static void frame_digest_equals_one_strip_per_frame(ctest_t *test) {
    struct render_list list = fresh_list();
    struct render_area area = {64 * 3 + 7, 64 + 50, 64 * 9, 64 * 5};
    struct render_box_style style = {{64 * 2, 64, 0, 64 * 3}, 64, half_blue, red};
    CHECK(test, render_list_box(&list, &area, &style));
    struct raster_rows rows = {pixels, 16, 0, 8};
    raster_rows(&list, NULL, &rows);
    CHECK_EQ_U64(test, raster_frame_digest(&list, NULL), render_digest(14695981039346656037u, pixels, sizeof pixels));
}

CTEST_SUITE("render_raster",
            { "opaque_box_covers_whole_pixels", opaque_box_covers_whole_pixels },
            { "half_pixel_edge_gets_half_coverage", half_pixel_edge_gets_half_coverage },
            { "translucent_box_blends_over_the_one_below", translucent_box_blends_over_the_one_below },
            { "strip_draws_only_its_rows", strip_draws_only_its_rows },
            { "frame_digest_equals_one_strip_per_frame", frame_digest_equals_one_strip_per_frame })

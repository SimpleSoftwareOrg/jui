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

static bool add_boxes(struct render_list *list) {
    struct render_box_style under = {{0, 0, 0, 0}, 0, red, red};
    struct render_box_style over = {{64, 64, 64, 64}, 0, half_blue, half_blue};
    struct render_area first = {64 * 2 + 9, 64, 64 * 8, 64 * 5};
    struct render_area second = {64 * 4, 64 * 2 + 30, 64 * 9, 64 * 5};
    return render_list_box(list, &first, &under) && render_list_box(list, &second, &over);
}

static void windows_rastered_in_turn_equal_the_whole_list(ctest_t *test) {
    static struct render_list list;
    list = fresh_list();
    CHECK(test, add_boxes(&list));
    uint64_t whole = raster_frame_digest(&list, NULL);
    static const struct render_surface surface = {16, 8, 0, 0};
    render_list_reset(&list, storage, 1, &surface);
    CHECK(test, add_boxes(&list));
    struct raster_rows rows = {pixels, 16, 0, 8};
    raster_rows(&list, NULL, &rows);
    render_list_reset(&list, storage, 1, &surface);
    render_list_window(&list, 1);
    CHECK(test, add_boxes(&list));
    raster_over(&list, NULL, &rows);
    CHECK_EQ_U64(test, render_digest(14695981039346656037u, pixels, sizeof pixels), whole);
}

static void rows_start_from_the_clear_colour(ctest_t *test) {
    struct render_list list = fresh_list();
    struct raster_rows rows = {pixels, 16, 0, 8};
    list.clear = (struct render_colour){10, 20, 30, 255};
    raster_rows(&list, NULL, &rows);
    const uint8_t *corner = pixel_at(15, 7);
    CHECK(test, corner[0] == 10 && corner[1] == 20 && corner[2] == 30 && corner[3] == 255);
    list.clear = half_blue;
    raster_rows(&list, NULL, &rows);
    CHECK(test, pixel_at(0, 0)[2] == 128 && pixel_at(0, 0)[3] == 128 && pixel_at(0, 0)[0] == 0);
}

CTEST_SUITE("render_raster", { "rows_start_from_the_clear_colour", rows_start_from_the_clear_colour },
            { "windows_rastered_in_turn_equal_the_whole_list", windows_rastered_in_turn_equal_the_whole_list },
            { "opaque_box_covers_whole_pixels", opaque_box_covers_whole_pixels },
            { "half_pixel_edge_gets_half_coverage", half_pixel_edge_gets_half_coverage },
            { "translucent_box_blends_over_the_one_below", translucent_box_blends_over_the_one_below },
            { "strip_draws_only_its_rows", strip_draws_only_its_rows },
            { "frame_digest_equals_one_strip_per_frame", frame_digest_equals_one_strip_per_frame })

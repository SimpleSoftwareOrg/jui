#include "ctest/ctest.h"
#include "render/images/images.h"

enum { page_side = 8, texel_bytes = 4 };

static struct images_pool pool;
static uint8_t page_texels[page_side * page_side * texel_bytes];

static struct images_size sized(int32_t width, int32_t height) {
    struct images_size size = {width, height};
    return size;
}

static void place_and_find_share_a_shelf(ctest_t *test) {
    images_reset(&pool, (struct render_area){0, 64, 128, 64});
    const struct render_area *first = images_place(&pool, 1, sized(30, 10));
    CHECK(test, first != NULL);
    CHECK_EQ_U64(test, (uint64_t)first->left, 1);
    CHECK_EQ_U64(test, (uint64_t)first->top, 65);
    CHECK_EQ_U64(test, (uint64_t)first->width, 30);
    const struct render_area *second = images_place(&pool, 2, sized(20, 12));
    CHECK(test, second != NULL);
    CHECK_EQ_U64(test, (uint64_t)second->left, 33);
    CHECK_EQ_U64(test, (uint64_t)second->top, 65);
    CHECK(test, images_find(&pool, 1) == first);
    CHECK(test, images_place(&pool, 1, sized(30, 10)) == first);
    CHECK(test, images_find(&pool, 3) == NULL);
    CHECK_EQ_U64(test, pool.shelf_count, 1);
}

static void stalest_shelf_goes_first(ctest_t *test) {
    images_reset(&pool, (struct render_area){0, 0, 64, 32});
    CHECK(test, images_place(&pool, 1, sized(60, 14)) != NULL);
    images_next_frame(&pool);
    CHECK(test, images_place(&pool, 2, sized(60, 14)) != NULL);
    images_next_frame(&pool);
    CHECK(test, images_find(&pool, 2) != NULL);
    const struct render_area *third = images_place(&pool, 3, sized(60, 14));
    CHECK(test, third != NULL);
    CHECK_EQ_U64(test, (uint64_t)third->top, 1);
    CHECK(test, images_find(&pool, 1) == NULL);
    CHECK(test, images_find(&pool, 2) != NULL);
    CHECK_EQ_U64(test, pool.evictions, 1);
    CHECK(test, images_place(&pool, 4, sized(60, 14)) == NULL);
}

static void stale_shelves_at_the_bottom_give_their_rows_back(ctest_t *test) {
    images_reset(&pool, (struct render_area){0, 0, 64, 64});
    CHECK(test, images_place(&pool, 1, sized(60, 62)) != NULL);
    images_next_frame(&pool);
    const struct render_area *small = images_place(&pool, 2, sized(10, 10));
    CHECK(test, small != NULL);
    CHECK(test, images_find(&pool, 1) == NULL);
    const struct render_area *taller = images_place(&pool, 3, sized(10, 20));
    CHECK(test, taller != NULL);
    CHECK_EQ_U64(test, (uint64_t)small->top, 1);
    CHECK_EQ_U64(test, (uint64_t)taller->top, 17);
    CHECK_EQ_U64(test, pool.shelf_count, 2);
    CHECK_EQ_U64(test, pool.evictions, 1);
}

static void sizes_outside_the_band_are_refused(ctest_t *test) {
    images_reset(&pool, (struct render_area){0, 0, 64, 32});
    CHECK(test, images_place(&pool, 1, sized(63, 4)) == NULL);
    CHECK(test, images_place(&pool, 2, sized(10, 31)) == NULL);
    CHECK(test, images_place(&pool, 3, sized(0, 4)) == NULL);
    CHECK(test, images_place(&pool, 4, sized(62, 14)) != NULL);
}

static void fit_keeps_the_aspect_and_never_grows(ctest_t *test) {
    struct images_size photo = images_fit(sized(4000, 3000), sized(400, 400));
    CHECK_EQ_U64(test, (uint64_t)photo.width, 400);
    CHECK_EQ_U64(test, (uint64_t)photo.height, 300);
    struct images_size small = images_fit(sized(100, 50), sized(400, 400));
    CHECK_EQ_U64(test, (uint64_t)small.width, 100);
    CHECK_EQ_U64(test, (uint64_t)small.height, 50);
    struct images_size tall = images_fit(sized(10, 1000), sized(100, 100));
    CHECK_EQ_U64(test, (uint64_t)tall.width, 1);
    CHECK_EQ_U64(test, (uint64_t)tall.height, 100);
}

static void write_copies_rows_and_repeats_the_edge(ctest_t *test) {
    const uint8_t pixels[] = {10, 11, 12, 13, 20, 21, 22, 23, 30, 31, 32, 33, 40, 41, 42, 43};
    struct render_area texels = {2, 2, 2, 2};
    struct images_page page = {page_texels, page_side};
    struct render_area written = images_write(&texels, page, (struct images_pixels){pixels, sized(2, 2), 8});
    CHECK_EQ_U64(test, (uint64_t)written.left, 1);
    CHECK_EQ_U64(test, (uint64_t)written.width, 4);
    CHECK_EQ_U64(test, page_texels[(2 * page_side + 2) * texel_bytes], 10);
    CHECK_EQ_U64(test, page_texels[(3 * page_side + 3) * texel_bytes + 3], 43);
    CHECK_EQ_U64(test, page_texels[(1 * page_side + 1) * texel_bytes], 10);
    CHECK_EQ_U64(test, page_texels[(2 * page_side + 4) * texel_bytes], 20);
    CHECK_EQ_U64(test, page_texels[(4 * page_side + 1) * texel_bytes], 30);
    struct render_area refused = images_write(&texels, page, (struct images_pixels){pixels, sized(1, 2), 8});
    CHECK_EQ_U64(test, (uint64_t)refused.width, 0);
}

CTEST_SUITE("images",
            {"place_and_find_share_a_shelf", place_and_find_share_a_shelf},
            {"stalest_shelf_goes_first", stalest_shelf_goes_first},
            {"stale_shelves_at_the_bottom_give_their_rows_back", stale_shelves_at_the_bottom_give_their_rows_back},
            {"sizes_outside_the_band_are_refused", sizes_outside_the_band_are_refused},
            {"fit_keeps_the_aspect_and_never_grows", fit_keeps_the_aspect_and_never_grows},
            {"write_copies_rows_and_repeats_the_edge", write_copies_rows_and_repeats_the_edge})

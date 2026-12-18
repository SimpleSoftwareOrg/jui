#include "ctest/ctest.h"
#include "text/atlas/atlas.h"

enum { side = 128, texel_bytes = 4 };

static struct text_atlas atlas;
static uint8_t texels[side * side * texel_bytes];

static void reserve_cedes_the_bottom_rows(ctest_t *test) {
    CHECK(test, text_atlas_reset(&atlas, texels, side));
    CHECK_EQ_U64(test, (uint64_t)atlas.rows, side);
    struct render_area band = text_atlas_reserve(&atlas, 48);
    CHECK_EQ_U64(test, (uint64_t)band.top, 80);
    CHECK_EQ_U64(test, (uint64_t)band.height, 48);
    CHECK_EQ_U64(test, (uint64_t)band.width, side);
    CHECK_EQ_U64(test, (uint64_t)atlas.shelves[0].height, 80);
    CHECK_EQ_U64(test, atlas.shelf_count, 1);
}

static void reserve_keeps_room_for_glyphs(ctest_t *test) {
    CHECK(test, text_atlas_reset(&atlas, texels, side));
    struct render_area most = text_atlas_reserve(&atlas, 1000);
    CHECK_EQ_U64(test, (uint64_t)most.height, side - text_atlas_side_least);
    CHECK_EQ_U64(test, (uint64_t)atlas.rows, text_atlas_side_least);
    struct render_area none = text_atlas_reserve(&atlas, -5);
    CHECK_EQ_U64(test, (uint64_t)none.height, 0);
    CHECK_EQ_U64(test, (uint64_t)atlas.shelves[0].height, side);
}

CTEST_SUITE("atlas",
            {"reserve_cedes_the_bottom_rows", reserve_cedes_the_bottom_rows},
            {"reserve_keeps_room_for_glyphs", reserve_keeps_room_for_glyphs})

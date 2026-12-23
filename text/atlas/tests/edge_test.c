#include <string.h>

#include "ctest/ctest.h"
#include "rect_font.h"
#include "render/raster/raster.h"
#include "text/atlas/atlas.h"

enum {
    store_side = 64,
    frame_width = 72,
    frame_height = 100,
    pixel_bytes = 4,
    scale_factor = 4,
    range_pixels = 1,
    rounding_limit = 1,
};

struct placed_glyph {
    struct render_area area;
    uint8_t pixels[frame_width * frame_height * pixel_bytes];
};

static struct text_atlas atlas;
static uint8_t texels[store_side * store_side * pixel_bytes];
static uint8_t font_bytes[rect_font_buffer_bytes];
static struct font_face face;
static struct render_instance storage[1];
static struct placed_glyph top_left;
static struct placed_glyph top_only;
static struct placed_glyph left_only;
static struct placed_glyph middle;

static bool open_store(const struct glyph_spec *specs, uint32_t count) {
    if (!rect_font_open(&face, font_bytes, specs, count)) {
        return false;
    }
    if (!text_atlas_reset(&atlas, texels, store_side)) {
        return false;
    }
    return text_atlas_add_face(&atlas, &face) == 0;
}

static bool draw_glyph(uint32_t glyph, struct placed_glyph *out) {
    const struct text_atlas_glyph *entry = text_atlas_lookup(&atlas, 0, glyph);
    if (entry == NULL || entry->state != text_atlas_ready) {
        return false;
    }
    out->area = entry->texels;
    struct render_surface surface = {frame_width, frame_height, store_side, store_side};
    struct render_list list;
    render_list_reset(&list, storage, 1, &surface);
    struct render_area place = {0, 0, entry->texels.width * scale_factor * render_subpixels, entry->texels.height * scale_factor * render_subpixels};
    struct render_glyph_style style = {entry->texels, range_pixels * render_subpixels, {0, 0, 0, 255}};
    if (!render_list_glyph(&list, &place, &style)) {
        return false;
    }
    memset(out->pixels, 0, sizeof out->pixels);
    struct render_atlas view = text_atlas_view(&atlas);
    struct raster_rows rows = {out->pixels, frame_width, 0, frame_height};
    raster_rows(&list, &view, &rows);
    return true;
}

static uint32_t max_difference(const uint8_t *first, const uint8_t *second) {
    uint32_t worst = 0;
    for (size_t i = 0; i < frame_width * frame_height * pixel_bytes; i++) {
        uint32_t diff = first[i] > second[i] ? (uint32_t)(first[i] - second[i]) : (uint32_t)(second[i] - first[i]);
        worst = diff > worst ? diff : worst;
    }
    return worst;
}

static bool render_top_row(void) {
    static const struct glyph_spec specs[2] = {{375, 625}, {375, 625}};
    if (!open_store(specs, 2)) {
        return false;
    }
    if (text_atlas_lookup(&atlas, 0, 0) == NULL || text_atlas_lookup(&atlas, 0, 1) == NULL) {
        return false;
    }
    if (text_atlas_step(&atlas, 2) != 2) {
        return false;
    }
    return draw_glyph(0, &top_left) && draw_glyph(1, &top_only);
}

static bool render_second_row(void) {
    static const struct glyph_spec specs[3] = {{375, 300}, {375, 625}, {375, 625}};
    if (!open_store(specs, 3)) {
        return false;
    }
    for (uint32_t i = 0; i < 3; i++) {
        if (text_atlas_lookup(&atlas, 0, i) == NULL) {
            return false;
        }
    }
    if (text_atlas_step(&atlas, 3) != 3) {
        return false;
    }
    return draw_glyph(1, &left_only) && draw_glyph(2, &middle);
}

static void glyph_looks_same_at_left_top_and_middle(ctest_t *test) {
    CHECK(test, render_top_row());
    CHECK_EQ_I64(test, top_only.area.top, top_left.area.top);
    CHECK(test, top_only.area.left > top_left.area.left);
    CHECK(test, render_second_row());
    CHECK_EQ_I64(test, left_only.area.left, top_left.area.left);
    CHECK(test, left_only.area.top > top_left.area.top);
    CHECK_EQ_I64(test, middle.area.top, left_only.area.top);
    CHECK(test, middle.area.left > left_only.area.left);
    CHECK_EQ_I64(test, left_only.area.width, middle.area.width);
    CHECK_EQ_I64(test, top_only.area.width, middle.area.width);
    CHECK(test, max_difference(top_left.pixels, middle.pixels) <= rounding_limit);
    CHECK(test, max_difference(top_only.pixels, middle.pixels) <= rounding_limit);
    CHECK(test, max_difference(left_only.pixels, middle.pixels) <= rounding_limit);
}

CTEST_SUITE("atlas_edge", {"glyph_looks_same_at_left_top_and_middle", glyph_looks_same_at_left_top_and_middle})

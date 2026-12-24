#include "ctest/ctest.h"
#include "text/glyph/glyph.h"
#include "tools/fonts/chunks/icons_material.h"
#include "tools/fonts/chunks/noto_mono_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_mono_regular_latin.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_cyrillic.h"
#include "tools/fonts/chunks/noto_semibold_greek.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"
#include "tools/fonts/chunks/roboto_medium_cyrillic.h"
#include "tools/fonts/chunks/roboto_medium_greek.h"
#include "tools/fonts/chunks/roboto_medium_latin.h"
#include "tools/fonts/chunks/roboto_regular_cyrillic.h"
#include "tools/fonts/chunks/roboto_regular_greek.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum {
    curve_pieces = 8,
    piece_capacity = msdf_segment_capacity * curve_pieces,
    tile_bytes = msdf_texel_capacity * msdf_channels
};

typedef struct {
    struct msdf_point begin;
    struct msdf_point finish;
} Piece;

static const double glyph_pixels = 32.0;
static const double field_range = 4.0;
static const double probes = 16.0;
static const double off_centre = 0.503;
static const double beside = 0.03;
static const double least_length = 1.6;

static struct font_face face;
static struct glyph_job job;
static uint8_t pixels[tile_bytes];
static Piece pieces[piece_capacity];
static uint32_t piece_count;

static struct msdf_point between(struct msdf_point begin, struct msdf_point finish, double share) {
    struct msdf_point result = {begin.horizontal + (finish.horizontal - begin.horizontal) * share, begin.vertical + (finish.vertical - begin.vertical) * share};
    return result;
}

static struct msdf_point point_on(const struct msdf_segment *segment, double share) {
    const struct msdf_point *points = segment->points;
    return segment->order == 1 ? between(points[0], points[1], share)
                               : between(between(points[0], points[1], share), between(points[1], points[2], share), share);
}

static void cut_into_pieces(const struct msdf_shape *shape) {
    piece_count = 0;
    for (int32_t i = 0; i < shape->segment_count; i++) {
        const struct msdf_segment *segment = &shape->segments[i];
        uint32_t count = segment->order == 1 ? 1 : curve_pieces;
        for (uint32_t piece = 0; piece < count; piece++) {
            pieces[piece_count] = (Piece){point_on(segment, (double)piece / count), point_on(segment, (double)(piece + 1) / count)};
            piece_count++;
        }
    }
}

static bool inked(struct msdf_point point) {
    int32_t turns = 0;
    for (uint32_t i = 0; i < piece_count; i++) {
        struct msdf_point begin = pieces[i].begin;
        struct msdf_point finish = pieces[i].finish;
        bool rises = begin.vertical <= point.vertical;
        if (rises != (finish.vertical <= point.vertical)) {
            double share = (point.vertical - begin.vertical) / (finish.vertical - begin.vertical);
            bool right = begin.horizontal + (finish.horizontal - begin.horizontal) * share > point.horizontal;
            turns += right ? (rises ? 1 : -1) : 0;
        }
    }
    return turns != 0;
}

static double amount(double value) {
    return value < 0.0 ? -value : value;
}

static double hidden_length(const Piece *piece) {
    double across = piece->finish.horizontal - piece->begin.horizontal;
    double along = piece->finish.vertical - piece->begin.vertical;
    double length = amount(across) > amount(along) ? amount(across) : amount(along);
    double hidden = 0.0;
    for (double probe = off_centre; length > 0.0 && probe < probes; probe += 1.0) {
        struct msdf_point middle = between(piece->begin, piece->finish, probe / probes);
        struct msdf_point left = {middle.horizontal - along / length * beside, middle.vertical + across / length * beside};
        struct msdf_point right = {middle.horizontal + along / length * beside, middle.vertical - across / length * beside};
        hidden += inked(left) && inked(right) ? length / probes : 0.0;
    }
    return hidden;
}

static bool has_hidden_edges(const struct msdf_shape *shape) {
    cut_into_pieces(shape);
    double hidden = 0.0;
    for (uint32_t i = 0; i < piece_count; i++) {
        hidden += hidden_length(&pieces[i]);
    }
    return hidden > least_length;
}

static uint32_t glyphs_with_hidden_edges(ctest_t *test, const unsigned char *bytes, size_t size) {
    CHECK(test, font_open(&face, bytes, (uint32_t)size));
    glyph_open(&job, &face, glyph_pixels, field_range);
    uint32_t found = 0;
    for (uint32_t glyph = 0; glyph < face.glyph_count; glyph++) {
        CHECK(test, glyph_measure(&job, glyph));
        bool drawn = job.box.inked && glyph_render(&job, pixels, job.box.width * msdf_channels);
        CHECK(test, drawn == job.box.inked);
        found += drawn && has_hidden_edges(&job.shape) ? 1 : 0;
    }
    return found;
}

static void corners(struct msdf_shape *shape, const struct msdf_point *points, uint32_t count) {
    msdf_shape_move(shape, points[0]);
    for (uint32_t i = 1; i < count; i++) {
        msdf_shape_line(shape, points[i]);
    }
}

static bool hidden_in(const struct msdf_point *first, uint32_t first_count, const struct msdf_point *second, uint32_t second_count) {
    const struct msdf_point nowhere = {0.0, 0.0};
    msdf_shape_reset(&job.shape, 1.0, nowhere);
    corners(&job.shape, first, first_count);
    if (second_count > 0) {
        corners(&job.shape, second, second_count);
    }
    return msdf_shape_finish(&job.shape) && has_hidden_edges(&job.shape);
}

static void an_edge_with_ink_on_both_sides_is_hidden(ctest_t *test) {
    const struct msdf_point stem[] = {{0, 0}, {0, 20}, {4, 20}, {4, 0}};
    const struct msdf_point bar[] = {{2, 8}, {2, 12}, {12, 12}, {12, 8}};
    const struct msdf_point apart[] = {{6, 8}, {6, 12}, {12, 12}, {12, 8}};
    const struct msdf_point inside[] = {{1, 8}, {1, 12}, {3, 12}, {3, 8}};
    const struct msdf_point hole[] = {{1, 8}, {3, 8}, {3, 12}, {1, 12}};
    const struct msdf_point crossing[] = {{0, 0}, {0, 20}, {10, 20}, {10, 8}, {-2, 8}, {-2, 10}, {8, 10}, {8, 18}, {4, 18}, {4, 0}};
    CHECK(test, !hidden_in(stem, 4, stem, 0));
    CHECK(test, hidden_in(stem, 4, bar, 4));
    CHECK(test, !hidden_in(stem, 4, apart, 4));
    CHECK(test, hidden_in(stem, 4, inside, 4));
    CHECK(test, !hidden_in(stem, 4, hole, 4));
    CHECK(test, hidden_in(crossing, 10, crossing, 0));
}

static void noto_sans(ctest_t *test) {
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_regular_latin, noto_regular_latin_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_regular_cyrillic, noto_regular_cyrillic_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_regular_greek, noto_regular_greek_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_semibold_latin, noto_semibold_latin_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_semibold_cyrillic, noto_semibold_cyrillic_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_semibold_greek, noto_semibold_greek_len), 0);
}

static void roboto(ctest_t *test) {
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_regular_latin, roboto_regular_latin_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_regular_cyrillic, roboto_regular_cyrillic_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_regular_greek, roboto_regular_greek_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_medium_latin, roboto_medium_latin_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_medium_cyrillic, roboto_medium_cyrillic_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, roboto_medium_greek, roboto_medium_greek_len), 0);
}

static void code_and_icons(ctest_t *test) {
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_mono_regular_latin, noto_mono_regular_latin_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, noto_mono_regular_cyrillic, noto_mono_regular_cyrillic_len), 0);
    CHECK_EQ_U64(test, glyphs_with_hidden_edges(test, icons_material, icons_material_len), 0);
}

CTEST_SUITE("edges",
            { "an_edge_with_ink_on_both_sides_is_hidden", an_edge_with_ink_on_both_sides_is_hidden },
            { "no_letter_of_noto_sans_has_a_hidden_edge", noto_sans },
            { "no_letter_of_roboto_has_a_hidden_edge", roboto },
            { "no_sign_of_code_and_no_icon_has_a_hidden_edge", code_and_icons })

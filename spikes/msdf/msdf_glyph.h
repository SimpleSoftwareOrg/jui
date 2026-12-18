#ifndef JUI_MSDF_GLYPH_H
#define JUI_MSDF_GLYPH_H

#include "msdf.h"
#include "stb_config.h"

#ifndef MSDF_ARENA_CAPACITY
#define MSDF_ARENA_CAPACITY 8192
#endif

struct msdf_arena {
    unsigned char bytes[MSDF_ARENA_CAPACITY];
    size_t top;
    size_t peak;
    int failures;
};

struct msdf_explicit_point {
    short point[2];
    short before[2];
    short after[2];
};

struct msdf_raw_outline {
    unsigned char flags[MSDF_SEGMENT_CAPACITY];
    short columns[MSDF_SEGMENT_CAPACITY];
    short rows[MSDF_SEGMENT_CAPACITY];
    unsigned short ends[MSDF_SEGMENT_CAPACITY];
    int point_count;
    int contour_count;
};

struct msdf_glyph_box {
    double plane_left;
    double plane_bottom;
    double plane_right;
    double plane_top;
    int width;
    int height;
    int advance;
    int inked;
};

struct msdf_glyph_job {
    struct msdf_shape shape;
    struct msdf_tile tile;
    struct msdf_arena arena;
    stbtt_fontinfo font;
    stbtt_vertex *vertices;
    struct msdf_raw_outline raw;
    struct msdf_explicit_point explicit_points[MSDF_SEGMENT_CAPACITY];
    struct msdf_glyph_box box;
    struct msdf_point translation;
    double glyph_pixels;
    double range;
    double units_per_em;
    int vertex_count;
    int explicit_count;
};

int msdf_glyph_open(struct msdf_glyph_job *job, const unsigned char *font_bytes, double glyph_pixels, double range);
int msdf_glyph_measure(struct msdf_glyph_job *job, int glyph);
int msdf_glyph_render(struct msdf_glyph_job *job, unsigned char *pixels, int stride);
int msdf_glyph_collect_explicit(struct msdf_glyph_job *job, int glyph);
int msdf_glyph_is_explicit(const struct msdf_glyph_job *job, const short point[2], const short before[2],
                           const short after[2]);

#endif

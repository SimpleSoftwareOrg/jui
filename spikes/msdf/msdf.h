#ifndef JUI_MSDF_H
#define JUI_MSDF_H

#ifndef MSDF_SEGMENT_CAPACITY
#define MSDF_SEGMENT_CAPACITY 160
#endif
#ifndef MSDF_TEXEL_CAPACITY
#define MSDF_TEXEL_CAPACITY 2304
#endif

struct msdf_point {
    double horizontal;
    double vertical;
};

struct msdf_segment {
    struct msdf_point points[3];
    struct msdf_point offset;
    struct msdf_point low;
    struct msdf_point high;
    int order;
    int linear;
    int colour;
    int corner;
    int previous;
};

struct msdf_shape {
    struct msdf_segment segments[MSDF_SEGMENT_CAPACITY];
    struct msdf_point start;
    struct msdf_point last;
    struct msdf_point translation;
    double scale;
    int segment_count;
    int contour_first;
    int open;
    int overflow;
};

struct msdf_tile {
    float field[MSDF_TEXEL_CAPACITY * 3];
    unsigned char stencil[MSDF_TEXEL_CAPACITY];
    signed char sign_match[MSDF_TEXEL_CAPACITY];
    double crossing_columns[MSDF_SEGMENT_CAPACITY * 2];
    signed char crossing_steps[MSDF_SEGMENT_CAPACITY * 2];
    short order[MSDF_SEGMENT_CAPACITY];
    short class_ends[4];
    int crossing_count;
    double range;
    int width;
    int height;
};

void msdf_shape_reset(struct msdf_shape *shape, double scale, struct msdf_point translation);
void msdf_shape_move(struct msdf_shape *shape, struct msdf_point point);
void msdf_shape_line(struct msdf_shape *shape, struct msdf_point point);
void msdf_shape_quad(struct msdf_shape *shape, struct msdf_point control, struct msdf_point point);
int msdf_shape_finish(struct msdf_shape *shape);
int msdf_generate(struct msdf_shape *shape, struct msdf_tile *tile, unsigned char *pixels, int stride);

#endif

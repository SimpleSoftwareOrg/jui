#ifndef JUI_TEXT_MSDF_H
#define JUI_TEXT_MSDF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum msdf_limits {
    msdf_segment_capacity = 160,
    msdf_texel_capacity = 2304,
    msdf_channels = 3,
    msdf_segment_points = 3,
    msdf_crossing_capacity = 320,
    msdf_colour_classes = 4,
    msdf_word_bits = 32,
    msdf_flag_words = msdf_texel_capacity / msdf_word_bits,
};

struct msdf_point {
    double horizontal;
    double vertical;
};

struct msdf_segment {
    struct msdf_point points[msdf_segment_points];
    struct msdf_point offset;
    struct msdf_point low;
    struct msdf_point high;
    int32_t order;
    bool linear;
    int32_t colour;
    bool corner;
    int32_t previous;
};

struct msdf_shape {
    struct msdf_segment segments[msdf_segment_capacity];
    struct msdf_point start;
    struct msdf_point last;
    struct msdf_point translation;
    double scale;
    int32_t segment_count;
    int32_t contour_first;
    bool open;
    bool overflow;
};

struct msdf_tile {
    float field[msdf_texel_capacity * msdf_channels];
    uint32_t flagged[msdf_flag_words];
    uint32_t guarded[msdf_flag_words];
    uint32_t decided[msdf_flag_words];
    uint32_t inverted[msdf_flag_words];
    double crossing_columns[msdf_crossing_capacity];
    int32_t crossing_steps[msdf_crossing_capacity];
    int32_t order[msdf_segment_capacity];
    int32_t class_ends[msdf_colour_classes];
    int32_t crossing_count;
    double range;
    int32_t width;
    int32_t height;
};

void msdf_shape_reset_raw(struct msdf_shape *shape, double scale, const struct msdf_point *translation);
void msdf_shape_move_raw(struct msdf_shape *shape, double horizontal, double vertical);
void msdf_shape_line_raw(struct msdf_shape *shape, double horizontal, double vertical);
void msdf_shape_quad_raw(struct msdf_shape *shape, const struct msdf_point *control, const struct msdf_point *point);

static inline void msdf_shape_reset(struct msdf_shape *shape, double scale, struct msdf_point translation) {
    msdf_shape_reset_raw(shape, scale, &translation);
}

static inline void msdf_shape_move(struct msdf_shape *shape, struct msdf_point point) {
    msdf_shape_move_raw(shape, point.horizontal, point.vertical);
}

static inline void msdf_shape_line(struct msdf_shape *shape, struct msdf_point point) {
    msdf_shape_line_raw(shape, point.horizontal, point.vertical);
}

static inline void msdf_shape_quad(struct msdf_shape *shape, struct msdf_point control, struct msdf_point point) {
    msdf_shape_quad_raw(shape, &control, &point);
}
__attribute__((warn_unused_result)) bool msdf_shape_finish(struct msdf_shape *shape);
__attribute__((warn_unused_result)) bool msdf_generate(struct msdf_shape *shape, struct msdf_tile *tile, uint8_t *pixels, int32_t stride);
__attribute__((warn_unused_result)) double msdf_floor(double value);
__attribute__((warn_unused_result)) double msdf_ceiling(double value);
__attribute__((warn_unused_result)) int32_t msdf_whole(double value);

#endif

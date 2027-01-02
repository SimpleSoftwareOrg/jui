#ifndef JUI_TEXT_MSDF_INTERNAL_H
#define JUI_TEXT_MSDF_INTERNAL_H

#include "text/msdf/msdf.h"

enum msdf_colour {
    colour_black = 0,
    colour_red = 1,
    colour_green = 2,
    colour_yellow = 3,
    colour_blue = 4,
    colour_magenta = 5,
    colour_cyan = 6,
    colour_white = 7,
};

enum msdf_indices {
    channel_red = 0,
    channel_green = 1,
    channel_blue = 2,
    hit_nearest = 3,
    hit_count = 4,
    point_first = 0,
    point_second = 1,
    point_third = 2,
    order_line = 1,
    order_quad = 2,
    cubic_roots = 3,
    quadratic_roots = 2,
    corner_count = 4,
    class_white = 0,
    class_yellow = 1,
    class_cyan = 2,
    class_other = 3,
};

static const double unit_half = 0.5;
static const double unit_twice = 2.0;
static const float field_half = 0.5f;

struct msdf_hit {
    double squared;
    double parameter;
    double orthogonality;
    int32_t segment;
};

struct msdf_probe {
    const struct msdf_shape *shape;
    const struct msdf_tile *tile;
    struct msdf_point point;
    struct msdf_hit found[msdf_colour_classes];
};

__attribute__((warn_unused_result)) static inline struct msdf_point point_make(double horizontal, double vertical) {
    struct msdf_point point = {horizontal, vertical};
    return point;
}

__attribute__((warn_unused_result)) static inline struct msdf_point point_add(struct msdf_point left, struct msdf_point right) {
    return point_make(left.horizontal + right.horizontal, left.vertical + right.vertical);
}

__attribute__((warn_unused_result)) static inline struct msdf_point point_sub(struct msdf_point left, struct msdf_point right) {
    return point_make(left.horizontal - right.horizontal, left.vertical - right.vertical);
}

__attribute__((warn_unused_result)) static inline struct msdf_point point_scale(struct msdf_point point, double factor) {
    return point_make(point.horizontal * factor, point.vertical * factor);
}

__attribute__((warn_unused_result)) static inline double point_dot(struct msdf_point left, struct msdf_point right) {
    return left.horizontal * right.horizontal + left.vertical * right.vertical;
}

__attribute__((warn_unused_result)) static inline double point_cross(struct msdf_point left, struct msdf_point right) {
    return left.horizontal * right.vertical - left.vertical * right.horizontal;
}

__attribute__((warn_unused_result)) static inline struct msdf_point point_unit(struct msdf_point point) {
    double length = __builtin_elementwise_sqrt(point_dot(point, point));
    return point_make(point.horizontal / length, point.vertical / length);
}

__attribute__((warn_unused_result)) static inline bool point_equal(struct msdf_point left, struct msdf_point right) {
    return left.horizontal == right.horizontal && left.vertical == right.vertical;
}

__attribute__((warn_unused_result)) static inline double clamp_unit(double value) {
    double raised = value < 0.0 ? 0.0 : value;
    return raised > 1.0 ? 1.0 : raised;
}

__attribute__((warn_unused_result)) static inline bool is_nan(double value) {
    return value != value;
}

__attribute__((warn_unused_result)) static inline float median_of(float first, float second, float third) {
    float low = first < second ? first : second;
    float high = first > second ? first : second;
    float middle = high < third ? high : third;
    return low > middle ? low : middle;
}

__attribute__((warn_unused_result)) static inline float median_texel(const float *texel) {
    return median_of(texel[channel_red], texel[channel_green], texel[channel_blue]);
}

enum msdf_bits { bit_word_shift = 5, bit_word_mask = msdf_word_bits - 1 };

__attribute__((warn_unused_result)) static inline bool bit_get(const uint32_t *bits, int32_t index) {
    uint32_t place = (uint32_t)index;
    return ((bits[place >> bit_word_shift] >> (place & bit_word_mask)) & 1u) != 0;
}

static inline void bit_put(uint32_t *bits, int32_t index, bool value) {
    uint32_t place = (uint32_t)index;
    uint32_t mask = 1u << (place & bit_word_mask);
    bits[place >> bit_word_shift] = value ? bits[place >> bit_word_shift] | mask : bits[place >> bit_word_shift] & ~mask;
}

static inline void bits_clear(uint32_t *bits) {
    for (uint32_t word = 0; word < msdf_flag_words; word++) {
        bits[word] = 0;
    }
}

__attribute__((warn_unused_result)) double msdf_cube_root(double value);
void msdf_solve_quadratic(double square_factor, double linear_factor, double constant, double roots[quadratic_roots]);
void msdf_solve_cubic(const double factors[cubic_roots], double roots[cubic_roots]);
__attribute__((warn_unused_result)) struct msdf_point msdf_segment_end(const struct msdf_segment *segment);
void msdf_colour_contour(struct msdf_shape *shape);
void msdf_probe_open(struct msdf_probe *probe, const struct msdf_shape *shape, const struct msdf_tile *tile);
void msdf_channel_hits_raw(struct msdf_probe *probe, double horizontal, double vertical, const struct msdf_hit *hits[hit_count]);
__attribute__((warn_unused_result)) double msdf_nearest_distance_raw(const struct msdf_shape *shape, const struct msdf_tile *tile,
                                                                     double horizontal, double vertical);
__attribute__((warn_unused_result)) double msdf_pseudo_distance_raw(const struct msdf_shape *shape, const struct msdf_hit *hit,
                                                                    double horizontal, double vertical);

static inline void msdf_channel_hits(struct msdf_probe *probe, struct msdf_point point, const struct msdf_hit *hits[hit_count]) {
    msdf_channel_hits_raw(probe, point.horizontal, point.vertical, hits);
}

__attribute__((warn_unused_result)) static inline double msdf_nearest_distance(const struct msdf_shape *shape,
                                                                               const struct msdf_tile *tile, struct msdf_point point) {
    return msdf_nearest_distance_raw(shape, tile, point.horizontal, point.vertical);
}

__attribute__((warn_unused_result)) static inline double msdf_pseudo_distance(const struct msdf_shape *shape, const struct msdf_hit *hit,
                                                                              struct msdf_point point) {
    return msdf_pseudo_distance_raw(shape, hit, point.horizontal, point.vertical);
}
void msdf_row_crossings(const struct msdf_shape *shape, struct msdf_tile *tile, double row);
void msdf_correct_errors(const struct msdf_shape *shape, struct msdf_tile *tile);
void msdf_decide_plain(struct msdf_tile *tile);
void msdf_find_errors(const struct msdf_shape *shape, struct msdf_tile *tile, bool checks_distance);

#endif

#ifndef JUI_MSDF_INTERNAL_H
#define JUI_MSDF_INTERNAL_H

#include "msdf.h"

enum msdf_colour {
    colour_black = 0,
    colour_red = 1,
    colour_green = 2,
    colour_yellow = 3,
    colour_blue = 4,
    colour_magenta = 5,
    colour_cyan = 6,
    colour_white = 7
};

enum { channel_count = 3, hit_nearest = 3, hit_count = 4 };

struct msdf_hit {
    double squared;
    double parameter;
    double orthogonality;
    int segment;
};

static inline struct msdf_point point_make(double horizontal, double vertical)
{
    struct msdf_point point;
    point.horizontal = horizontal;
    point.vertical = vertical;
    return point;
}

static inline struct msdf_point point_add(struct msdf_point left, struct msdf_point right)
{
    return point_make(left.horizontal + right.horizontal, left.vertical + right.vertical);
}

static inline struct msdf_point point_sub(struct msdf_point left, struct msdf_point right)
{
    return point_make(left.horizontal - right.horizontal, left.vertical - right.vertical);
}

static inline struct msdf_point point_scale(struct msdf_point point, double factor)
{
    return point_make(point.horizontal * factor, point.vertical * factor);
}

static inline double point_dot(struct msdf_point left, struct msdf_point right)
{
    return left.horizontal * right.horizontal + left.vertical * right.vertical;
}

static inline double point_cross(struct msdf_point left, struct msdf_point right)
{
    return left.horizontal * right.vertical - left.vertical * right.horizontal;
}

static inline struct msdf_point point_unit(struct msdf_point point)
{
    double length = __builtin_sqrt(point_dot(point, point));
    return point_make(point.horizontal / length, point.vertical / length);
}

static inline int point_equal(struct msdf_point left, struct msdf_point right)
{
    return left.horizontal == right.horizontal && left.vertical == right.vertical;
}

static inline double clamp_unit(double value)
{
    if (value < 0.0) {
        value = 0.0;
    }
    if (value > 1.0) {
        value = 1.0;
    }
    return value;
}

static inline int is_nan(double value)
{
    return value != value;
}

static inline float median_of(float first, float second, float third)
{
    float low = first < second ? first : second;
    float high = first > second ? first : second;
    float middle = high < third ? high : third;
    return low > middle ? low : middle;
}

static inline float median_texel(const float *texel)
{
    return median_of(texel[0], texel[1], texel[2]);
}

static inline double floor_of(double value)
{
    double truncated = (double)(long long)value;
    return truncated > value ? truncated - 1.0 : truncated;
}

double msdf_cube_root(double value);
void msdf_solve_quadratic(double square_factor, double linear_factor, double constant, double roots[2]);
void msdf_solve_cubic(const double factors[3], double roots[3]);
struct msdf_point msdf_segment_end(const struct msdf_segment *segment);
void msdf_colour_contour(struct msdf_shape *shape);
void msdf_channel_hits(const struct msdf_shape *shape, const struct msdf_tile *tile, struct msdf_point point,
                       struct msdf_hit hits[hit_count]);
double msdf_pseudo_distance(const struct msdf_shape *shape, const struct msdf_hit *hit, struct msdf_point point);
void msdf_row_crossings(const struct msdf_shape *shape, struct msdf_tile *tile, double row);
void msdf_correct_errors(const struct msdf_shape *shape, struct msdf_tile *tile);

#endif

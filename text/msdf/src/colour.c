#include "internal.h"

enum { teardrop_split_limit = 2, thirds = 3, fresh_colour_count = 3, colour_shift_wrap = 3, teardrop_step = 46, teardrop_span = 16, turn_count = 3 };

static const double corner_sine_limit = 0.03;
static const uint64_t colouring_seed = 629441337420ull;
static const uint64_t fresh_colour_divisor = 3;
static const double one_third = 0.3333333333333333;
static const double two_thirds = 0.6666666666666666;
static const double five_ninths = 0.5555555555555556;
static const double four_ninths = 0.4444444444444444;

static struct msdf_point start_direction(const struct msdf_segment *segment) {
    return point_sub(segment->points[point_second], segment->points[point_first]);
}

static struct msdf_point end_direction(const struct msdf_segment *segment) {
    return point_sub(segment->points[segment->order], segment->points[segment->order - 1]);
}

__attribute__((noinline)) static bool forms_corner(const struct msdf_segment *before, const struct msdf_segment *after) {
    struct msdf_point incoming = end_direction(before);
    struct msdf_point outgoing = start_direction(after);
    if (point_dot(incoming, outgoing) <= 0.0) {
        return true;
    }
    return !(__builtin_fabs(point_cross(point_unit(incoming), point_unit(outgoing))) <= corner_sine_limit);
}

static int32_t mark_corners(struct msdf_segment *segments, int32_t count) {
    int32_t corners = 0;
    for (int32_t index = 0; index < count; index++) {
        segments[index].corner = forms_corner(&segments[index == 0 ? count - 1 : index - 1], &segments[index]);
        corners += segments[index].corner ? 1 : 0;
    }
    return corners;
}

static void reverse_segments(struct msdf_segment *segments, int32_t first, int32_t last) {
    while (first < last) {
        struct msdf_segment swap = segments[first];
        segments[first] = segments[last];
        segments[last] = swap;
        first++;
        last--;
    }
}

static void rotate_to_first_corner(struct msdf_segment *segments, int32_t count) {
    int32_t first_corner = 0;
    while (!segments[first_corner].corner) {
        first_corner++;
    }
    if (first_corner > 0) {
        const int32_t firsts[turn_count] = {0, first_corner, 0};
        const int32_t lasts[turn_count] = {first_corner - 1, count - 1, count - 1};
        for (int32_t turn = 0; turn < turn_count; turn++) {
            reverse_segments(segments, firsts[turn], lasts[turn]);
        }
    }
}

static int32_t switch_colour(int32_t colour, uint64_t *seed, int32_t banned) {
    static const int32_t fresh_colours[fresh_colour_count] = {colour_cyan, colour_magenta, colour_yellow};
    int32_t combined = colour & banned;
    if (combined == colour_red || combined == colour_green || combined == colour_blue) {
        return combined ^ colour_white;
    }
    if (colour == colour_black || colour == colour_white) {
        int32_t picked = fresh_colours[*seed % fresh_colour_divisor];
        *seed /= fresh_colour_divisor;
        return picked;
    }
    int32_t shifted = colour << (1 + ((*seed & 1u) != 0 ? 1 : 0));
    *seed >>= 1;
    return (shifted | (shifted >> colour_shift_wrap)) & colour_white;
}

static void colour_corners(struct msdf_segment *segments, int32_t count, int32_t corners) {
    uint64_t seed = colouring_seed;
    int32_t spline = 0;
    int32_t colour = colour_white;
    int32_t initial = colour_black;
    for (int32_t index = 0; index < count; index++) {
        if (index == 0 || segments[index].corner) {
            colour = switch_colour(colour, &seed, spline == corners - 1 ? initial : colour_black);
            initial = index == 0 ? colour : initial;
            spline++;
        }
        segments[index].colour = colour;
    }
}

static struct msdf_point blend(struct msdf_point from, struct msdf_point target, double weight) {
    return point_add(point_scale(from, 1.0 - weight), point_scale(target, weight));
}

static struct msdf_point curve_at(const struct msdf_segment *segment, double parameter) {
    struct msdf_point base = segment->points[point_first];
    struct msdf_point first = point_sub(segment->points[point_second], base);
    if (segment->order == order_line) {
        return point_add(base, point_scale(first, parameter));
    }
    struct msdf_point second = point_add(point_sub(segment->points[point_third], point_scale(segment->points[point_second], unit_twice)), base);
    return point_add(point_add(base, point_scale(first, unit_twice * parameter)), point_scale(second, parameter * parameter));
}

static void split_in_thirds(const struct msdf_segment *whole, struct msdf_segment *pieces) {
    const struct msdf_segment source = *whole;
    const struct msdf_point *points = source.points;
    const struct msdf_point cuts[thirds + 1] = {points[point_first], curve_at(&source, one_third), curve_at(&source, two_thirds), points[source.order]};
    for (int32_t index = 0; index < thirds; index++) {
        pieces[index] = source;
        pieces[index].points[point_first] = cuts[index];
        pieces[index].points[source.order] = cuts[index + 1];
    }
    if (source.order == order_quad) {
        pieces[point_first].points[point_second] = blend(points[point_first], points[point_second], one_third);
        struct msdf_point early = blend(points[point_first], points[point_second], five_ninths);
        pieces[point_second].points[point_second] = blend(early, blend(points[point_second], points[point_third], four_ninths), unit_half);
        pieces[point_third].points[point_second] = blend(points[point_second], points[point_third], two_thirds);
    }
}

static int32_t split_teardrop(struct msdf_shape *shape, int32_t count) {
    int32_t first = shape->contour_first;
    int32_t total = count * thirds;
    if (first + total > msdf_segment_capacity) {
        shape->overflow = true;
        return 0;
    }
    for (int32_t index = count - 1; index >= 0; index--) {
        split_in_thirds(&shape->segments[first + index], &shape->segments[first + index * thirds]);
    }
    shape->segment_count = first + total;
    return total;
}

static void teardrop_colours(int32_t colours[thirds]) {
    uint64_t seed = colouring_seed;
    int32_t colour = colour_white;
    colours[point_second] = colour_white;
    for (int32_t index = point_first; index < thirds; index += point_third) {
        colour = switch_colour(colour, &seed, colour_black);
        colours[index] = colour;
    }
}

static void colour_teardrop(struct msdf_shape *shape, int32_t count) {
    struct msdf_segment *segments = shape->segments + shape->contour_first;
    int32_t colours[thirds];
    teardrop_colours(colours);
    if (count <= teardrop_split_limit) {
        int32_t pieces_per_colour = count;
        int32_t pieces = split_teardrop(shape, count);
        for (int32_t index = 0; index < pieces; index++) {
            segments[index].colour = colours[index / pieces_per_colour];
        }
        return;
    }
    for (int32_t index = 0; index < count; index++) {
        segments[index].colour = colours[(count - 1 + teardrop_step * index) / (teardrop_span * (count - 1))];
    }
}

void msdf_colour_contour(struct msdf_shape *shape) {
    struct msdf_segment *segments = shape->segments + shape->contour_first;
    int32_t count = shape->segment_count - shape->contour_first;
    int32_t corners = count > 0 ? mark_corners(segments, count) : 0;
    if (corners > 0) {
        rotate_to_first_corner(segments, count);
    }
    if (corners == 1) {
        colour_teardrop(shape, count);
    } else if (corners > 1) {
        colour_corners(segments, count, corners);
    }
}

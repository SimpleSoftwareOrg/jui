#include "msdf_internal.h"

enum { teardrop_split_limit = 2, thirds = 3, split_capacity = 6 };

static const double corner_sine_limit = 0.03;
static const unsigned long long colouring_seed = 629441337420ull;

static struct msdf_point transformed(const struct msdf_shape *shape, struct msdf_point point)
{
    return point_make(shape->scale * point.horizontal + shape->translation.horizontal, shape->scale * point.vertical + shape->translation.vertical);
}

static struct msdf_segment *append_segment(struct msdf_shape *shape, int order)
{
    struct msdf_segment *segment;
    if (shape->segment_count >= MSDF_SEGMENT_CAPACITY) {
        shape->overflow = 1;
        return 0;
    }
    segment = &shape->segments[shape->segment_count];
    shape->segment_count += 1;
    segment->order = order;
    segment->colour = colour_white;
    segment->corner = 0;
    return segment;
}

static void append_line(struct msdf_shape *shape, struct msdf_point from, struct msdf_point target)
{
    struct msdf_segment *segment = append_segment(shape, 1);
    if (segment) {
        segment->points[0] = from;
        segment->points[1] = target;
    }
}

static void link_contour(struct msdf_shape *shape)
{
    int first = shape->contour_first, last = shape->segment_count - 1, index;
    for (index = first; index <= last; index += 1) {
        shape->segments[index].previous = index == first ? last : index - 1;
    }
}

static void close_contour(struct msdf_shape *shape)
{
    if (!shape->open) {
        return;
    }
    if (!point_equal(shape->start, shape->last)) {
        append_line(shape, shape->last, shape->start);
    }
    if (!shape->overflow) {
        msdf_colour_contour(shape);
        link_contour(shape);
    }
    shape->contour_first = shape->segment_count;
    shape->open = 0;
}

void msdf_shape_reset(struct msdf_shape *shape, double scale, struct msdf_point translation)
{
    shape->scale = scale;
    shape->translation = translation;
    shape->segment_count = 0;
    shape->contour_first = 0;
    shape->open = 0;
    shape->overflow = 0;
}

void msdf_shape_move(struct msdf_shape *shape, struct msdf_point point)
{
    close_contour(shape);
    shape->start = transformed(shape, point);
    shape->last = shape->start;
    shape->open = 1;
}

void msdf_shape_line(struct msdf_shape *shape, struct msdf_point point)
{
    struct msdf_point target = transformed(shape, point);
    append_line(shape, shape->last, target);
    shape->last = target;
}

void msdf_shape_quad(struct msdf_shape *shape, struct msdf_point control, struct msdf_point point)
{
    struct msdf_point target = transformed(shape, point);
    struct msdf_segment *segment = append_segment(shape, 2);
    if (segment) {
        segment->points[0] = shape->last;
        segment->points[1] = transformed(shape, control);
        segment->points[2] = target;
    }
    shape->last = target;
}

int msdf_shape_finish(struct msdf_shape *shape)
{
    close_contour(shape);
    return shape->overflow ? -1 : 0;
}

struct msdf_point msdf_segment_end(const struct msdf_segment *segment)
{
    return segment->points[segment->order];
}

static struct msdf_point start_direction(const struct msdf_segment *segment)
{
    return point_sub(segment->points[1], segment->points[0]);
}

static struct msdf_point end_direction(const struct msdf_segment *segment)
{
    return point_sub(segment->points[segment->order], segment->points[segment->order - 1]);
}

static int forms_corner(const struct msdf_segment *before, const struct msdf_segment *after)
{
    struct msdf_point incoming = end_direction(before), outgoing = start_direction(after);
    if (point_dot(incoming, outgoing) <= 0.0) {
        return 1;
    }
    return !(__builtin_fabs(point_cross(point_unit(incoming), point_unit(outgoing))) <= corner_sine_limit);
}

static int mark_corners(struct msdf_segment *segments, int count)
{
    int corners = 0, i;
    for (i = 0; i < count; i += 1) {
        segments[i].corner = forms_corner(&segments[i == 0 ? count - 1 : i - 1], &segments[i]);
        corners += segments[i].corner;
    }
    return corners;
}

static void reverse_segments(struct msdf_segment *segments, int first, int last)
{
    struct msdf_segment swap;
    while (first < last) {
        swap = segments[first];
        segments[first] = segments[last];
        segments[last] = swap;
        first += 1;
        last -= 1;
    }
}

static void rotate_to_first_corner(struct msdf_segment *segments, int count)
{
    int first_corner = 0;
    while (!segments[first_corner].corner) {
        first_corner += 1;
    }
    if (first_corner > 0) {
        reverse_segments(segments, 0, first_corner - 1);
        reverse_segments(segments, first_corner, count - 1);
        reverse_segments(segments, 0, count - 1);
    }
}

static int switch_colour(int colour, unsigned long long *seed, int banned)
{
    static const int fresh_colours[3] = { colour_cyan, colour_magenta, colour_yellow };
    int combined = colour & banned, shifted, picked;
    if (combined == colour_red || combined == colour_green || combined == colour_blue) {
        return combined ^ colour_white;
    }
    if (colour == colour_black || colour == colour_white) {
        picked = fresh_colours[*seed % 3];
        *seed /= 3;
        return picked;
    }
    shifted = colour << (1 + (int)(*seed & 1));
    *seed >>= 1;
    return (shifted | (shifted >> 3)) & colour_white;
}

static void colour_corners(struct msdf_segment *segments, int count, int corners)
{
    unsigned long long seed = colouring_seed;
    int spline = 0, colour = switch_colour(colour_white, &seed, colour_black), initial = colour, i;
    for (i = 0; i < count; i += 1) {
        if (i > 0 && segments[i].corner) {
            spline += 1;
            colour = switch_colour(colour, &seed, spline == corners - 1 ? initial : colour_black);
        }
        segments[i].colour = colour;
    }
}

static struct msdf_point blend(struct msdf_point from, struct msdf_point target, double weight)
{
    return point_add(point_scale(from, 1.0 - weight), point_scale(target, weight));
}

static struct msdf_point curve_at(const struct msdf_segment *segment, double parameter)
{
    struct msdf_point base = segment->points[0];
    struct msdf_point first = point_sub(segment->points[1], base);
    struct msdf_point second;
    if (segment->order == 1) {
        return point_add(base, point_scale(first, parameter));
    }
    second = point_add(point_sub(segment->points[2], point_scale(segment->points[1], 2.0)), base);
    return point_add(point_add(base, point_scale(first, 2.0 * parameter)), point_scale(second, parameter * parameter));
}

static void make_piece(struct msdf_segment *piece, const struct msdf_segment *source, struct msdf_point from,
                       struct msdf_point target)
{
    *piece = *source;
    piece->points[0] = from;
    piece->points[source->order] = target;
}

static void split_in_thirds(const struct msdf_segment *source, struct msdf_segment pieces[thirds])
{
    const struct msdf_point *points = source->points;
    struct msdf_point one_third = curve_at(source, 1.0 / 3.0), two_thirds = curve_at(source, 2.0 / 3.0);
    make_piece(&pieces[0], source, points[0], one_third);
    make_piece(&pieces[1], source, one_third, two_thirds);
    make_piece(&pieces[2], source, two_thirds, points[source->order]);
    if (source->order == 2) {
        pieces[0].points[1] = blend(points[0], points[1], 1.0 / 3.0);
        pieces[1].points[1] = blend(blend(points[0], points[1], 5.0 / 9.0), blend(points[1], points[2], 4.0 / 9.0), 0.5);
        pieces[2].points[1] = blend(points[1], points[2], 2.0 / 3.0);
    }
}

static int split_teardrop(struct msdf_shape *shape, int count)
{
    struct msdf_segment pieces[split_capacity];
    int first = shape->contour_first, total = count * thirds, i;
    if (first + total > MSDF_SEGMENT_CAPACITY) {
        shape->overflow = 1;
        return 0;
    }
    for (i = 0; i < count; i += 1) {
        split_in_thirds(&shape->segments[first + i], &pieces[i * thirds]);
    }
    for (i = 0; i < total; i += 1) {
        shape->segments[first + i] = pieces[i];
    }
    shape->segment_count = first + total;
    return total;
}

static void colour_teardrop(struct msdf_shape *shape, int count)
{
    unsigned long long seed = colouring_seed;
    struct msdf_segment *segments = shape->segments + shape->contour_first;
    int colours[thirds], i;
    colours[0] = switch_colour(colour_white, &seed, colour_black);
    colours[1] = colour_white;
    colours[2] = switch_colour(colours[0], &seed, colour_black);
    if (count <= teardrop_split_limit) {
        int pieces_per_colour = count;
        count = split_teardrop(shape, count);
        for (i = 0; i < count; i += 1) {
            segments[i].colour = colours[i / pieces_per_colour];
        }
        return;
    }
    for (i = 0; i < count; i += 1) {
        segments[i].colour = colours[(count - 1 + 46 * i) / (16 * (count - 1))];
    }
}

void msdf_colour_contour(struct msdf_shape *shape)
{
    struct msdf_segment *segments = shape->segments + shape->contour_first;
    int count = shape->segment_count - shape->contour_first;
    int corners = count > 0 ? mark_corners(segments, count) : 0;
    if (corners > 0) {
        rotate_to_first_corner(segments, count);
    }
    if (corners == 1) {
        colour_teardrop(shape, count);
    } else if (corners > 1) {
        colour_corners(segments, count, corners);
    }
}

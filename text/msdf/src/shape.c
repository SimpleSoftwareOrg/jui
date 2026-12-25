#include "internal.h"

static struct msdf_point transformed(const struct msdf_shape *shape, struct msdf_point point) {
    return point_make(shape->scale * point.horizontal + shape->translation.horizontal, shape->scale * point.vertical + shape->translation.vertical);
}

static struct msdf_segment *append_segment(struct msdf_shape *shape, int32_t order) {
    if (shape->segment_count >= msdf_segment_capacity) {
        shape->overflow = true;
        return NULL;
    }
    struct msdf_segment *segment = &shape->segments[shape->segment_count];
    shape->segment_count++;
    segment->order = order;
    segment->colour = colour_white;
    segment->corner = false;
    return segment;
}

static void append_line(struct msdf_shape *shape, struct msdf_point from, struct msdf_point target) {
    struct msdf_segment *segment = append_segment(shape, order_line);
    if (segment != NULL) {
        segment->points[point_first] = from;
        segment->points[point_second] = target;
    }
}

static void link_contour(struct msdf_shape *shape) {
    int32_t first = shape->contour_first;
    int32_t last = shape->segment_count - 1;
    for (int32_t index = first; index <= last; index++) {
        shape->segments[index].previous = index == first ? last : index - 1;
    }
}

static void close_contour(struct msdf_shape *shape) {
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
    shape->open = false;
}

void msdf_shape_reset_raw(struct msdf_shape *shape, double scale, const struct msdf_point *translation) {
    shape->scale = scale;
    shape->translation = *translation;
    shape->segment_count = 0;
    shape->contour_first = 0;
    shape->open = false;
    shape->overflow = false;
}

void msdf_shape_move_raw(struct msdf_shape *shape, double horizontal, double vertical) {
    close_contour(shape);
    shape->start = transformed(shape, point_make(horizontal, vertical));
    shape->last = shape->start;
    shape->open = true;
}

void msdf_shape_line_raw(struct msdf_shape *shape, double horizontal, double vertical) {
    struct msdf_point target = transformed(shape, point_make(horizontal, vertical));
    append_line(shape, shape->last, target);
    shape->last = target;
}

void msdf_shape_quad_raw(struct msdf_shape *shape, const struct msdf_point *control, const struct msdf_point *point) {
    struct msdf_point target = transformed(shape, *point);
    struct msdf_segment *segment = append_segment(shape, order_quad);
    if (segment != NULL) {
        segment->points[point_first] = shape->last;
        segment->points[point_second] = transformed(shape, *control);
        segment->points[point_third] = target;
    }
    shape->last = target;
}

bool msdf_shape_finish(struct msdf_shape *shape) {
    close_contour(shape);
    return !shape->overflow;
}

struct msdf_point msdf_segment_end(const struct msdf_segment *segment) {
    return segment->points[segment->order];
}

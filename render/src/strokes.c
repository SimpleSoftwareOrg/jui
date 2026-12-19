#include "render/src/internal.h"

enum stroke_constants { halves = 2 };

static const int32_t wide_reach = 2;
static const int32_t miter_reach = render_miter_limit;

static const float turn_floor = 0.001f;

struct stroke_walk {
    struct render_list *list;
    const struct render_path *path;
    const struct render_stroke_style *style;
    uint32_t segments;
    float travelled;
};

static struct list_vector scaled(struct list_vector vector, float factor) {
    struct list_vector result = {vector.across * factor, vector.down * factor};
    return result;
}

static struct list_vector difference(struct list_vector first, struct list_vector second) {
    struct list_vector result = {first.across - second.across, first.down - second.down};
    return result;
}

static struct list_vector point_of(const struct stroke_walk *walk, uint32_t index) {
    return list_point(walk->list, render_path_point(walk->path, index % walk->path->count));
}

static struct list_vector direction_of(const struct stroke_walk *walk, uint32_t segment) {
    struct list_vector along = difference(point_of(walk, segment + 1), point_of(walk, segment));
    float length = list_length(along);
    struct list_vector none = {0.0f, 0.0f};
    return length > 0.0f ? scaled(along, 1.0f / length) : none;
}

static bool has_segment(const struct stroke_walk *walk, uint32_t segment, int32_t step) {
    if (step < 0) {
        return segment > 0 || walk->path->closed;
    }
    return segment + 1 < walk->segments || walk->path->closed;
}

static bool joint_between(const struct stroke_walk *walk, uint32_t first, float *diamond) {
    struct list_vector before = direction_of(walk, first);
    struct list_vector after = direction_of(walk, (first + 1) % walk->segments);
    struct list_vector sum = {before.across + after.across, before.down + after.down};
    bool turned = list_length(before) > 0.0f && list_length(after) > 0.0f && list_length(sum) > turn_floor;
    *diamond = turned ? list_diamond(sum) : 0.0f;
    return turned;
}

static uint32_t ends_of(const struct stroke_walk *walk, uint32_t segment, float *planes) {
    uint32_t code = 0;
    uint32_t previous = segment == 0 ? walk->segments - 1 : segment - 1;
    if (has_segment(walk, segment, -1) && joint_between(walk, previous, &planes[0])) {
        code |= render_code_start_joint;
    }
    if (has_segment(walk, segment, 1) && joint_between(walk, segment, &planes[1])) {
        code |= render_code_end_joint;
    }
    return code;
}

static int32_t reach_of(const struct render_stroke_style *style, uint32_t code) {
    int32_t half_width = style->width / halves;
    bool mitred = style->join == render_join_miter && (code & (render_code_start_joint | render_code_end_joint)) != 0;
    return half_width * (mitred ? miter_reach : wide_reach) + render_subpixels;
}

static void fill_segment(struct render_instance *instance, const struct stroke_walk *walk, const float *planes, uint32_t code) {
    const struct render_stroke_style *style = walk->style;
    float kind = (float)render_kind_segment;
    float dash = style->dash > 0 && style->gap > 0 ? list_pixels(style->dash) : 0.0f;
    const float radii[render_vector_size] = {planes[0], planes[1], dash, list_pixels(style->gap)};
    const float params[render_vector_size] = {kind, list_pixels(style->width) / (float)halves, (float)code, list_pixels(style->phase) + walk->travelled};
    list_set_vector(instance->radii, radii);
    list_set_vector(instance->params, params);
    list_set_colour(instance->fill, style->colour);
    list_set_colour(instance->edge, style->colour);
}

static struct render_instance *segment_instance(struct stroke_walk *walk, uint32_t segment, uint32_t code) {
    struct render_point start = render_path_point(walk->path, segment);
    struct render_point end = render_path_point(walk->path, (segment + 1) % walk->path->count);
    struct render_area bounds = list_bounds(start, end, reach_of(walk->style, code));
    return list_next(walk->list, &bounds);
}

static bool add_segment(struct stroke_walk *walk, uint32_t segment) {
    struct list_vector start = point_of(walk, segment);
    struct list_vector end = point_of(walk, segment + 1);
    float length = list_length(difference(end, start));
    if (length <= 0.0f) {
        return true;
    }
    float planes[halves] = {0.0f, 0.0f};
    uint32_t code = ends_of(walk, segment, planes) | walk->style->cap | walk->style->join << render_code_join_shift;
    struct render_instance *instance = segment_instance(walk, segment, code);
    if (instance == NULL) {
        return false;
    }
    const float line[render_vector_size] = {start.across, start.down, end.across, end.down};
    list_set_vector(instance->extra, line);
    fill_segment(instance, walk, planes, code);
    walk->travelled += length;
    return true;
}

bool render_list_stroke(struct render_list *list, const struct render_path *path, const struct render_stroke_style *style) {
    if (path->count < halves || style->width <= 0) {
        return path->count >= halves;
    }
    struct stroke_walk walk = {list, path, style, path->closed ? path->count : path->count - 1, 0.0f};
    bool done = true;
    for (uint32_t segment = 0; segment < walk.segments && done; segment++) {
        done = add_segment(&walk, segment);
    }
    return done;
}

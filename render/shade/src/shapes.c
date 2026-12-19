#include "render/shade/src/internal.h"

enum shape_constants {
    cap_mask = 3,
    join_mask = 3,
    quadrant_second = 1,
    quadrant_third = 2,
    quadrant_fourth = 3,
    quadrant_end = 4
};

enum shape_slot {
    slot_first_across = 0,
    slot_first_down = 1,
    slot_second_across = 2,
    slot_second_down = 3,
    slot_dash = 2,
    slot_gap = 3,
    slot_phase = 3,
    slot_part = 2,
    slot_outer = 2,
    slot_inner = 3,
    slot_left = 1,
    slot_right = 2,
    slot_sides = 3
};

static const float half = 0.5f;
static const float shortest = 1e-6f;

struct shape_end {
    struct shade_point relative;
    struct shade_point direction;
    struct shade_point plane;
    float half_width;
    uint32_t join;
};

static float larger(float first, float second) {
    return first > second ? first : second;
}

static float smaller(float first, float second) {
    return first < second ? first : second;
}

static float absolute(float value) {
    return value < 0.0f ? -value : value;
}

static float length_of(float across, float down) {
    return __builtin_sqrtf(across * across + down * down);
}

static float dot(struct shade_point first, struct shade_point second) {
    return first.across * second.across + first.down * second.down;
}

static uint32_t code_of(float value) {
    return (uint32_t)shade_floor(value + half);
}

static struct shade_point diamond_direction(float diamond) {
    if (diamond < (float)quadrant_second) {
        return (struct shade_point){1.0f - diamond, diamond};
    }
    if (diamond < (float)quadrant_third) {
        return (struct shade_point){1.0f - diamond, (float)quadrant_third - diamond};
    }
    if (diamond < (float)quadrant_fourth) {
        return (struct shade_point){diamond - (float)quadrant_fourth, (float)quadrant_third - diamond};
    }
    return (struct shade_point){diamond - (float)quadrant_fourth, diamond - (float)quadrant_end};
}

static struct shade_point unit_direction(float diamond) {
    struct shade_point direction = diamond_direction(diamond);
    float length = length_of(direction.across, direction.down);
    struct shade_point unit = {direction.across / length, direction.down / length};
    return unit;
}

static float cap_distance(float beyond, float offset, float half_width, uint32_t cap) {
    if (cap == render_cap_round) {
        return length_of(larger(beyond, 0.0f), offset) - half_width;
    }
    return cap == render_cap_square ? beyond - half_width : beyond;
}

static float join_distance(const struct shape_end *end) {
    if (end->join == render_join_round) {
        return length_of(end->relative.across, end->relative.down) - end->half_width;
    }
    struct shade_point normal = {-end->direction.down, end->direction.across};
    struct shade_point mitre = {-end->plane.down, end->plane.across};
    float cosine = absolute(dot(end->direction, end->plane));
    float strip = absolute(dot(end->relative, normal)) - end->half_width;
    if (end->join == render_join_miter && cosine * (float)render_miter_limit >= 1.0f) {
        return strip;
    }
    return larger(strip, absolute(dot(end->relative, mitre)) - end->half_width * cosine);
}

static float dash_distance(const struct render_instance *instance, float along, float offset, uint32_t cap) {
    float dash = instance->radii[slot_dash];
    float period = dash + instance->radii[slot_gap];
    float place = along - period * (float)shade_floor(along / period);
    float outside = place < dash ? -smaller(place, dash - place) : smaller(place - dash, period - place);
    return cap_distance(outside, offset, instance->params[render_param_border], cap);
}

struct segment_frame {
    struct shade_point start;
    struct shade_point end;
    struct shade_point direction;
    float length;
    float along;
    float offset;
};

static struct segment_frame frame_of(const struct render_instance *instance, struct shade_point pixel) {
    const float *line = instance->extra;
    struct segment_frame frame = {{line[slot_first_across], line[slot_first_down]}, {line[slot_second_across], line[slot_second_down]},
                                  {0.0f, 0.0f}, 0.0f, 0.0f, 0.0f};
    float across = frame.end.across - frame.start.across;
    float down = frame.end.down - frame.start.down;
    frame.length = larger(length_of(across, down), shortest);
    frame.direction = (struct shade_point){across / frame.length, down / frame.length};
    struct shade_point relative = {pixel.across - frame.start.across, pixel.down - frame.start.down};
    struct shade_point normal = {-frame.direction.down, frame.direction.across};
    frame.along = dot(relative, frame.direction);
    frame.offset = dot(relative, normal);
    return frame;
}

static bool end_distance(const struct render_instance *instance, const struct segment_frame *frame, struct shade_point pixel, float *distance) {
    uint32_t code = code_of(instance->params[render_param_scale]);
    float half_width = instance->params[render_param_border];
    uint32_t join = (code >> render_code_join_shift) & join_mask;
    struct shape_end end = {{pixel.across - frame->end.across, pixel.down - frame->end.down}, frame->direction, {0.0f, 0.0f}, half_width, join};
    if ((code & render_code_end_joint) == 0) {
        *distance = larger(*distance, cap_distance(frame->along - frame->length, frame->offset, half_width, code & cap_mask));
        return true;
    }
    end.plane = unit_direction(instance->radii[slot_first_down]);
    if (dot(end.relative, end.plane) >= 0.0f) {
        return false;
    }
    *distance = frame->along > frame->length ? join_distance(&end) : *distance;
    return true;
}

static bool start_distance(const struct render_instance *instance, const struct segment_frame *frame, struct shade_point pixel, float *distance) {
    uint32_t code = code_of(instance->params[render_param_scale]);
    float half_width = instance->params[render_param_border];
    uint32_t join = (code >> render_code_join_shift) & join_mask;
    struct shape_end end = {{pixel.across - frame->start.across, pixel.down - frame->start.down}, frame->direction, {0.0f, 0.0f}, half_width, join};
    if ((code & render_code_start_joint) == 0) {
        *distance = larger(*distance, cap_distance(-frame->along, frame->offset, half_width, code & cap_mask));
        return true;
    }
    end.plane = unit_direction(instance->radii[slot_first_across]);
    if (dot(end.relative, end.plane) < 0.0f) {
        return false;
    }
    *distance = frame->along < 0.0f ? join_distance(&end) : *distance;
    return true;
}

void shade_segment(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    struct segment_frame frame = frame_of(instance, pixel);
    float distance = absolute(frame.offset) - instance->params[render_param_border];
    if (!start_distance(instance, &frame, pixel, &distance) || !end_distance(instance, &frame, pixel, &distance)) {
        return;
    }
    if (instance->radii[slot_dash] > 0.0f) {
        uint32_t cap = code_of(instance->params[render_param_scale]) & cap_mask;
        distance = larger(distance, dash_distance(instance, instance->params[slot_phase] + frame.along, frame.offset, cap));
    }
    shade_premultiplied(instance->fill, shade_coverage(distance), colour);
}

static float gradient_weight(const struct render_instance *instance, struct shade_point pixel) {
    const float *line = instance->radii;
    struct shade_point span = {line[slot_second_across] - line[slot_first_across], line[slot_second_down] - line[slot_first_down]};
    struct shade_point relative = {pixel.across - line[slot_first_across], pixel.down - line[slot_first_down]};
    float extent = dot(span, span);
    return extent > 0.0f ? smaller(larger(dot(relative, span) / extent, 0.0f), 1.0f) : 0.0f;
}

static float trapezoid_distance(const struct render_instance *instance, struct shade_point pixel, uint32_t sides) {
    const float *edges = instance->extra;
    float left = instance->params[slot_left];
    float right = instance->params[slot_right];
    float width = right - left;
    float fraction = (pixel.across - left) / width;
    float top = shade_mixed(edges[slot_first_across], edges[slot_first_down], fraction);
    float bottom = shade_mixed(edges[slot_second_across], edges[slot_second_down], fraction);
    float above = (top - pixel.down) / length_of(1.0f, (edges[slot_first_down] - edges[slot_first_across]) / width);
    float below = (pixel.down - bottom) / length_of(1.0f, (edges[slot_second_down] - edges[slot_second_across]) / width);
    float distance = larger(above, below);
    distance = (sides & render_code_left_side) != 0 ? larger(distance, left - pixel.across) : distance;
    return (sides & render_code_right_side) != 0 ? larger(distance, pixel.across - right) : distance;
}

void shade_trapezoid(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    uint32_t sides = code_of(instance->params[slot_sides]);
    bool before = (sides & render_code_left_side) == 0 && pixel.across < instance->params[slot_left];
    bool after = (sides & render_code_right_side) == 0 && pixel.across >= instance->params[slot_right];
    if (before || after) {
        return;
    }
    float weight = gradient_weight(instance, pixel);
    float mixed[render_colour_size];
    for (uint32_t index = 0; index < render_colour_size; index++) {
        mixed[index] = shade_mixed(shade_unit(instance->fill[index]), shade_unit(instance->edge[index]), weight);
    }
    float coverage = shade_coverage(trapezoid_distance(instance, pixel, sides));
    for (uint32_t index = 0; index < render_colour_channels; index++) {
        colour[index] = mixed[index] * mixed[render_alpha] * coverage;
    }
    colour[render_alpha] = mixed[render_alpha] * coverage;
}

void shade_arc(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    const float *circle = instance->extra;
    struct shade_point relative = {pixel.across - circle[slot_first_across], pixel.down - circle[slot_first_down]};
    float radius = length_of(relative.across, relative.down);
    float distance = radius - circle[slot_outer];
    distance = circle[slot_inner] > 0.0f ? larger(distance, circle[slot_inner] - radius) : distance;
    uint32_t part = code_of(instance->radii[slot_part]);
    if (part != render_code_part_whole) {
        struct shade_point first = unit_direction(instance->radii[slot_first_across]);
        struct shade_point last = unit_direction(instance->radii[slot_first_down]);
        float from_start = -(first.across * relative.down - first.down * relative.across);
        float to_end = last.across * relative.down - last.down * relative.across;
        float angular = part == render_code_part_reflex ? smaller(from_start, to_end) : larger(from_start, to_end);
        distance = larger(distance, angular);
    }
    shade_premultiplied(instance->fill, shade_coverage(distance), colour);
}

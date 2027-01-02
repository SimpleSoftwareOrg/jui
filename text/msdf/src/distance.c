#include "internal.h"

static const double bound_slack = 1.000000001;
static const double bound_floor = 0.000000001;
static const double factor_three = 3.0;

struct nearest_point {
    double squared;
    double parameter;
    struct msdf_point point;
};

static struct msdf_point curvature(const struct msdf_segment *segment) {
    return point_add(point_sub(segment->points[point_third], point_scale(segment->points[point_second], unit_twice)), segment->points[point_first]);
}

static struct msdf_point quad_at(const struct msdf_segment *segment, double parameter) {
    struct msdf_point first = point_scale(point_sub(segment->points[point_second], segment->points[point_first]), unit_twice * parameter);
    return point_add(point_add(segment->points[point_first], first), point_scale(curvature(segment), parameter * parameter));
}

static struct msdf_point quad_direction(const struct msdf_segment *segment, double parameter) {
    struct msdf_point first = point_scale(point_sub(segment->points[point_second], segment->points[point_first]), unit_twice);
    return point_add(first, point_scale(curvature(segment), unit_twice * parameter));
}

static void linear_nearest(const struct msdf_segment *segment, struct msdf_point point, struct nearest_point *nearest) {
    nearest->parameter = point_dot(point_sub(point, segment->points[point_first]), segment->offset) / point_dot(segment->offset, segment->offset);
    nearest->point = point_add(segment->points[point_first], point_scale(segment->offset, clamp_unit(nearest->parameter)));
    struct msdf_point offset = point_sub(point, nearest->point);
    nearest->squared = point_dot(offset, offset);
}

static void quad_endpoints(const struct msdf_segment *segment, struct msdf_point point, struct nearest_point *nearest) {
    struct msdf_point toward = point_sub(point, segment->points[point_first]);
    struct msdf_point lead = point_sub(segment->points[point_second], segment->points[point_first]);
    struct msdf_point tail = point_sub(segment->points[point_third], segment->points[point_second]);
    struct msdf_point back = point_sub(segment->points[point_third], point);
    double end_squared = point_dot(back, back);
    nearest->squared = point_dot(toward, toward);
    nearest->parameter = point_dot(toward, lead) / point_dot(lead, lead);
    if (end_squared < nearest->squared) {
        nearest->squared = end_squared;
        nearest->parameter = point_dot(point_sub(point, segment->points[point_second]), tail) / point_dot(tail, tail);
    }
    nearest->point = quad_at(segment, clamp_unit(nearest->parameter));
}

static void quad_candidates(const struct msdf_segment *segment, struct msdf_point point, double roots[cubic_roots]) {
    struct msdf_point toward = point_sub(point, segment->points[point_first]);
    struct msdf_point lead = point_sub(segment->points[point_second], segment->points[point_first]);
    struct msdf_point bend = curvature(segment);
    double inverse = 1.0 / point_dot(bend, bend);
    double factors[cubic_roots];
    factors[point_first] = factor_three * point_dot(lead, bend) * inverse;
    factors[point_second] = (unit_twice * point_dot(lead, lead) - point_dot(bend, toward)) * inverse;
    factors[point_third] = -point_dot(lead, toward) * inverse;
    msdf_solve_cubic(factors, roots);
}

static void quad_nearest(const struct msdf_segment *segment, struct msdf_point point, struct nearest_point *nearest) {
    quad_endpoints(segment, point, nearest);
    double roots[cubic_roots];
    quad_candidates(segment, point, roots);
    for (int32_t index = 0; index < cubic_roots; index++) {
        if (!(roots[index] >= 0.0 && roots[index] <= 1.0)) {
            continue;
        }
        struct msdf_point candidate = quad_at(segment, roots[index]);
        struct msdf_point offset = point_sub(candidate, point);
        double squared = point_dot(offset, offset);
        if (is_nan(nearest->squared) || squared < nearest->squared) {
            nearest->squared = squared;
            nearest->parameter = roots[index];
            nearest->point = candidate;
        }
    }
}

static void segment_hit(const struct msdf_shape *shape, int32_t index, struct msdf_point point, struct msdf_hit *hit) {
    const struct msdf_segment *segment = &shape->segments[index];
    struct nearest_point nearest;
    if (segment->linear) {
        linear_nearest(segment, point, &nearest);
    } else {
        quad_nearest(segment, point, &nearest);
    }
    struct msdf_point direction = segment->linear ? segment->offset : quad_direction(segment, clamp_unit(nearest.parameter));
    double cross = point_cross(point_unit(direction), point_unit(point_sub(nearest.point, point)));
    hit->squared = nearest.squared * (cross < 0.0 ? -1.0 : 1.0);
    hit->parameter = nearest.parameter;
    hit->orthogonality = __builtin_fabs(cross);
    hit->segment = index;
}

static bool is_closer(const struct msdf_hit *candidate, const struct msdf_hit *current) {
    double candidate_size = __builtin_fabs(candidate->squared);
    double current_size = __builtin_fabs(current->squared);
    if (candidate_size != current_size) {
        return candidate_size < current_size;
    }
    if (is_nan(candidate->orthogonality)) {
        return !is_nan(current->orthogonality);
    }
    return current->orthogonality < candidate->orthogonality;
}

static void no_hit(struct msdf_hit *hit) {
    *hit = (struct msdf_hit){__builtin_inf(), __builtin_nan(""), 0.0, -1};
}

static double outside_by(double low, double high, double value) {
    double distance = low - value > value - high ? low - value : value - high;
    return distance > 0.0 ? distance : 0.0;
}

static double bound_of(double squared) {
    return squared * bound_slack + bound_floor;
}

static bool cannot_be_closer(const struct msdf_segment *segment, struct msdf_point point, double bound) {
    double along = outside_by(segment->low.vertical, segment->high.vertical, point.vertical);
    if (along * along > bound) {
        return true;
    }
    double across = outside_by(segment->low.horizontal, segment->high.horizontal, point.horizontal);
    return across * across + along * along > bound;
}

static void class_hit(struct msdf_probe *probe, int32_t colour_class) {
    const struct msdf_tile *tile = probe->tile;
    struct msdf_hit *best = &probe->found[colour_class];
    double reach = __builtin_elementwise_sqrt(__builtin_fabs(best->squared)) + 1.0;
    double bound = bound_of(reach * reach);
    no_hit(best);
    int32_t first = colour_class == 0 ? 0 : tile->class_ends[colour_class - 1];
    for (int32_t index = first; index < tile->class_ends[colour_class]; index++) {
        if (cannot_be_closer(&probe->shape->segments[tile->order[index]], probe->point, bound)) {
            continue;
        }
        struct msdf_hit candidate;
        segment_hit(probe->shape, tile->order[index], probe->point, &candidate);
        if (is_closer(&candidate, best)) {
            *best = candidate;
            double nearer = bound_of(__builtin_fabs(candidate.squared));
            bound = nearer < bound ? nearer : bound;
        }
    }
}

enum { round_warm = 4, round_cool = 5, round_count = 6, place_count = 10 };

struct round {
    uint8_t first;
    uint8_t second;
};

static const struct round rounds[round_count] = {
    {class_white, class_yellow}, {class_white, class_cyan},
    {round_warm, class_other},   {round_warm, class_cyan},
    {round_cool, class_other},   {round_count + channel_red, class_cyan},
};

__attribute__((noinline)) void msdf_probe_open(struct msdf_probe *probe, const struct msdf_shape *shape, const struct msdf_tile *tile) {
    probe->shape = shape;
    probe->tile = tile;
    for (int32_t index = 0; index < msdf_colour_classes; index++) {
        no_hit(&probe->found[index]);
    }
}

__attribute__((noinline)) static void closest_hits(const struct msdf_hit *found, const struct msdf_hit *hits[hit_count]) {
    const struct msdf_hit *places[place_count] = {&found[class_white], &found[class_yellow], &found[class_cyan], &found[class_other]};
    for (int32_t index = 0; index < round_count; index++) {
        const struct msdf_hit *first = places[rounds[index].first];
        const struct msdf_hit *second = places[rounds[index].second];
        places[msdf_colour_classes + index] = is_closer(second, first) ? second : first;
    }
    for (int32_t index = 0; index < hit_count; index++) {
        hits[index] = places[round_count + index];
    }
}

void msdf_channel_hits_raw(struct msdf_probe *probe, double horizontal, double vertical, const struct msdf_hit *hits[hit_count]) {
    probe->point = point_make(horizontal, vertical);
    for (int32_t index = 0; index < msdf_colour_classes; index++) {
        class_hit(probe, index);
    }
    closest_hits(probe->found, hits);
}

static struct msdf_point prepared_end(const struct msdf_segment *segment) {
    return segment->linear ? point_add(segment->points[point_first], segment->offset) : segment->points[point_third];
}

static struct msdf_point prepared_direction(const struct msdf_segment *segment, bool at_end) {
    if (segment->linear) {
        return point_sub(prepared_end(segment), segment->points[point_first]);
    }
    if (at_end) {
        return point_sub(segment->points[point_third], segment->points[point_second]);
    }
    return point_sub(segment->points[point_second], segment->points[point_first]);
}

static bool beyond_end(const struct msdf_segment *segment, bool at_end, struct msdf_point point, double *pseudo) {
    struct msdf_point direction = point_unit(prepared_direction(segment, at_end));
    struct msdf_point offset = point_sub(point, at_end ? prepared_end(segment) : segment->points[point_first]);
    double along = point_dot(offset, direction);
    if (at_end ? !(along > 0.0) : !(along < 0.0)) {
        return false;
    }
    *pseudo = point_cross(offset, direction);
    return true;
}

double msdf_pseudo_distance_raw(const struct msdf_shape *shape, const struct msdf_hit *hit, double horizontal, double vertical) {
    if (hit->segment < 0) {
        return __builtin_inf();
    }
    struct msdf_point point = point_make(horizontal, vertical);
    double pseudo = 0.0;
    bool outside = hit->parameter < 0.0 || hit->parameter > 1.0;
    if (outside && beyond_end(&shape->segments[hit->segment], hit->parameter > 1.0, point, &pseudo) && pseudo * pseudo <= __builtin_fabs(hit->squared)) {
        return pseudo;
    }
    return hit->squared >= 0.0 ? __builtin_elementwise_sqrt(hit->squared) : -__builtin_elementwise_sqrt(-hit->squared);
}

double msdf_nearest_distance_raw(const struct msdf_shape *shape, const struct msdf_tile *tile, double horizontal, double vertical) {
    const struct msdf_hit *hits[hit_count];
    struct msdf_probe probe;
    struct msdf_point point = point_make(horizontal, vertical);
    msdf_probe_open(&probe, shape, tile);
    msdf_channel_hits(&probe, point, hits);
    return msdf_pseudo_distance(shape, hits[hit_nearest], point);
}

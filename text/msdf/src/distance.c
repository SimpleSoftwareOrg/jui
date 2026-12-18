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

static struct nearest_point linear_nearest(const struct msdf_segment *segment, struct msdf_point point) {
    struct nearest_point nearest;
    nearest.parameter = point_dot(point_sub(point, segment->points[point_first]), segment->offset) / point_dot(segment->offset, segment->offset);
    nearest.point = point_add(segment->points[point_first], point_scale(segment->offset, clamp_unit(nearest.parameter)));
    nearest.squared = point_dot(point_sub(point, nearest.point), point_sub(point, nearest.point));
    return nearest;
}

static struct nearest_point quad_endpoints(const struct msdf_segment *segment, struct msdf_point point) {
    struct nearest_point nearest;
    struct msdf_point toward = point_sub(point, segment->points[point_first]);
    struct msdf_point lead = point_sub(segment->points[point_second], segment->points[point_first]);
    struct msdf_point tail = point_sub(segment->points[point_third], segment->points[point_second]);
    struct msdf_point back = point_sub(segment->points[point_third], point);
    double end_squared = point_dot(back, back);
    nearest.squared = point_dot(toward, toward);
    nearest.parameter = point_dot(toward, lead) / point_dot(lead, lead);
    if (end_squared < nearest.squared) {
        nearest.squared = end_squared;
        nearest.parameter = point_dot(point_sub(point, segment->points[point_second]), tail) / point_dot(tail, tail);
    }
    nearest.point = quad_at(segment, clamp_unit(nearest.parameter));
    return nearest;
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

static struct nearest_point quad_nearest(const struct msdf_segment *segment, struct msdf_point point) {
    struct nearest_point nearest = quad_endpoints(segment, point);
    double roots[cubic_roots];
    quad_candidates(segment, point, roots);
    for (int32_t index = 0; index < cubic_roots; index++) {
        if (!(roots[index] >= 0.0 && roots[index] <= 1.0)) {
            continue;
        }
        struct msdf_point candidate = quad_at(segment, roots[index]);
        struct msdf_point offset = point_sub(candidate, point);
        double squared = point_dot(offset, offset);
        if (is_nan(nearest.squared) || squared < nearest.squared) {
            nearest.squared = squared;
            nearest.parameter = roots[index];
            nearest.point = candidate;
        }
    }
    return nearest;
}

static struct msdf_hit segment_hit(const struct msdf_shape *shape, int32_t index, struct msdf_point point) {
    const struct msdf_segment *segment = &shape->segments[index];
    struct nearest_point nearest = segment->linear ? linear_nearest(segment, point) : quad_nearest(segment, point);
    struct msdf_point direction = segment->linear ? segment->offset : quad_direction(segment, clamp_unit(nearest.parameter));
    double cross = point_cross(point_unit(direction), point_unit(point_sub(nearest.point, point)));
    struct msdf_hit hit;
    hit.squared = nearest.squared * (cross < 0.0 ? -1.0 : 1.0);
    hit.parameter = nearest.parameter;
    hit.orthogonality = __builtin_fabs(cross);
    hit.segment = index;
    return hit;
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

static struct msdf_hit no_hit(void) {
    struct msdf_hit hit = {__builtin_inf(), __builtin_nan(""), 0.0, -1};
    return hit;
}

static double outside_by(double low, double high, double value) {
    double distance = low - value > value - high ? low - value : value - high;
    return distance > 0.0 ? distance : 0.0;
}

static bool cannot_be_closer(const struct msdf_segment *segment, struct msdf_point point, double best) {
    double across = outside_by(segment->low.horizontal, segment->high.horizontal, point.horizontal);
    double along = outside_by(segment->low.vertical, segment->high.vertical, point.vertical);
    return across * across + along * along > best * bound_slack + bound_floor;
}

static struct msdf_hit class_hit(const struct msdf_shape *shape, const struct msdf_tile *tile, int32_t colour_class, struct msdf_point point) {
    struct msdf_hit best = no_hit();
    int32_t first = colour_class == 0 ? 0 : tile->class_ends[colour_class - 1];
    for (int32_t index = first; index < tile->class_ends[colour_class]; index++) {
        if (cannot_be_closer(&shape->segments[tile->order[index]], point, __builtin_fabs(best.squared))) {
            continue;
        }
        struct msdf_hit candidate = segment_hit(shape, tile->order[index], point);
        if (is_closer(&candidate, &best)) {
            best = candidate;
        }
    }
    return best;
}

static struct msdf_hit closer_of(struct msdf_hit first, struct msdf_hit second) {
    return is_closer(&second, &first) ? second : first;
}

void msdf_channel_hits(const struct msdf_shape *shape, const struct msdf_tile *tile, struct msdf_point point, struct msdf_hit hits[hit_count]) {
    hits[channel_blue] = class_hit(shape, tile, class_white, point);
    struct msdf_hit other = class_hit(shape, tile, class_yellow, point);
    struct msdf_hit warm = closer_of(hits[channel_blue], other);
    hits[hit_nearest] = class_hit(shape, tile, class_cyan, point);
    hits[channel_green] = closer_of(warm, hits[hit_nearest]);
    hits[channel_blue] = closer_of(hits[channel_blue], hits[hit_nearest]);
    other = class_hit(shape, tile, class_other, point);
    hits[channel_red] = closer_of(warm, other);
    hits[channel_blue] = closer_of(hits[channel_blue], other);
    hits[hit_nearest] = closer_of(hits[channel_red], hits[hit_nearest]);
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

double msdf_pseudo_distance(const struct msdf_shape *shape, const struct msdf_hit *hit, struct msdf_point point) {
    if (hit->segment < 0) {
        return __builtin_inf();
    }
    double pseudo = 0.0;
    bool outside = hit->parameter < 0.0 || hit->parameter > 1.0;
    if (outside && beyond_end(&shape->segments[hit->segment], hit->parameter > 1.0, point, &pseudo) && pseudo * pseudo <= __builtin_fabs(hit->squared)) {
        return pseudo;
    }
    return hit->squared >= 0.0 ? __builtin_elementwise_sqrt(hit->squared) : -__builtin_elementwise_sqrt(-hit->squared);
}

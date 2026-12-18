#include "msdf_internal.h"

enum { colour_classes = 4, cubic_roots = 3, quadratic_roots = 2 };

static const double bound_slack = 1.000000001;
static const double bound_floor = 0.000000001;

struct nearest_point {
    double squared;
    double parameter;
    struct msdf_point point;
};

static struct msdf_point curvature(const struct msdf_segment *segment)
{
    return point_add(point_sub(segment->points[2], point_scale(segment->points[1], 2.0)), segment->points[0]);
}

static struct msdf_point quad_at(const struct msdf_segment *segment, double parameter)
{
    struct msdf_point first = point_scale(point_sub(segment->points[1], segment->points[0]), 2.0 * parameter);
    return point_add(point_add(segment->points[0], first), point_scale(curvature(segment), parameter * parameter));
}

static struct msdf_point quad_direction(const struct msdf_segment *segment, double parameter)
{
    struct msdf_point first = point_scale(point_sub(segment->points[1], segment->points[0]), 2.0);
    return point_add(first, point_scale(curvature(segment), 2.0 * parameter));
}

static struct nearest_point linear_nearest(const struct msdf_segment *segment, struct msdf_point point)
{
    struct nearest_point nearest;
    nearest.parameter = point_dot(point_sub(point, segment->points[0]), segment->offset) /
                        point_dot(segment->offset, segment->offset);
    nearest.point = point_add(segment->points[0], point_scale(segment->offset, clamp_unit(nearest.parameter)));
    nearest.squared = point_dot(point_sub(point, nearest.point), point_sub(point, nearest.point));
    return nearest;
}

static struct nearest_point quad_endpoints(const struct msdf_segment *segment, struct msdf_point point)
{
    struct nearest_point nearest;
    struct msdf_point toward = point_sub(point, segment->points[0]);
    struct msdf_point lead = point_sub(segment->points[1], segment->points[0]);
    struct msdf_point tail = point_sub(segment->points[2], segment->points[1]);
    struct msdf_point back = point_sub(segment->points[2], point);
    double end_squared = point_dot(back, back);
    nearest.squared = point_dot(toward, toward);
    nearest.parameter = point_dot(toward, lead) / point_dot(lead, lead);
    if (end_squared < nearest.squared) {
        nearest.squared = end_squared;
        nearest.parameter = point_dot(point_sub(point, segment->points[1]), tail) / point_dot(tail, tail);
    }
    nearest.point = quad_at(segment, clamp_unit(nearest.parameter));
    return nearest;
}

static void quad_candidates(const struct msdf_segment *segment, struct msdf_point point, double roots[cubic_roots])
{
    struct msdf_point toward = point_sub(point, segment->points[0]);
    struct msdf_point lead = point_sub(segment->points[1], segment->points[0]);
    struct msdf_point bend = curvature(segment);
    double inverse = 1.0 / point_dot(bend, bend);
    double factors[cubic_roots];
    factors[0] = 3.0 * point_dot(lead, bend) * inverse;
    factors[1] = (2.0 * point_dot(lead, lead) - point_dot(bend, toward)) * inverse;
    factors[2] = -point_dot(lead, toward) * inverse;
    msdf_solve_cubic(factors, roots);
}

static struct nearest_point quad_nearest(const struct msdf_segment *segment, struct msdf_point point)
{
    struct nearest_point nearest = quad_endpoints(segment, point);
    struct msdf_point candidate, offset;
    double roots[cubic_roots], squared;
    int i;
    quad_candidates(segment, point, roots);
    for (i = 0; i < cubic_roots; i += 1) {
        if (!(roots[i] >= 0.0 && roots[i] <= 1.0)) {
            continue;
        }
        candidate = quad_at(segment, roots[i]);
        offset = point_sub(candidate, point);
        squared = point_dot(offset, offset);
        if (is_nan(nearest.squared) || squared < nearest.squared) {
            nearest.squared = squared;
            nearest.parameter = roots[i];
            nearest.point = candidate;
        }
    }
    return nearest;
}

static struct msdf_hit segment_hit(const struct msdf_shape *shape, int index, struct msdf_point point)
{
    const struct msdf_segment *segment = &shape->segments[index];
    struct nearest_point nearest = segment->linear ? linear_nearest(segment, point) : quad_nearest(segment, point);
    struct msdf_point direction = segment->linear ? segment->offset
                                                  : quad_direction(segment, clamp_unit(nearest.parameter));
    double cross = point_cross(point_unit(direction), point_unit(point_sub(nearest.point, point)));
    struct msdf_hit hit;
    hit.squared = nearest.squared * (cross < 0.0 ? -1.0 : 1.0);
    hit.parameter = nearest.parameter;
    hit.orthogonality = __builtin_fabs(cross);
    hit.segment = index;
    return hit;
}

static int is_closer(const struct msdf_hit *candidate, const struct msdf_hit *current)
{
    double candidate_size = __builtin_fabs(candidate->squared), current_size = __builtin_fabs(current->squared);
    if (candidate_size != current_size) {
        return candidate_size < current_size;
    }
    if (is_nan(candidate->orthogonality)) {
        return !is_nan(current->orthogonality);
    }
    return current->orthogonality < candidate->orthogonality;
}

static struct msdf_hit no_hit(void)
{
    struct msdf_hit hit;
    hit.squared = __builtin_inf();
    hit.parameter = __builtin_nan("");
    hit.orthogonality = 0.0;
    hit.segment = -1;
    return hit;
}

static int cannot_be_closer(const struct msdf_segment *segment, struct msdf_point point, double best)
{
    double across = segment->low.horizontal - point.horizontal > point.horizontal - segment->high.horizontal ? segment->low.horizontal - point.horizontal
                                                                        : point.horizontal - segment->high.horizontal;
    double along = segment->low.vertical - point.vertical > point.vertical - segment->high.vertical ? segment->low.vertical - point.vertical
                                                                       : point.vertical - segment->high.vertical;
    across = across > 0.0 ? across : 0.0;
    along = along > 0.0 ? along : 0.0;
    return across * across + along * along > best * bound_slack + bound_floor;
}

static struct msdf_hit class_hit(const struct msdf_shape *shape, const struct msdf_tile *tile, int colour_class,
                                 struct msdf_point point)
{
    struct msdf_hit best = no_hit(), candidate;
    int first = colour_class == 0 ? 0 : tile->class_ends[colour_class - 1], i;
    for (i = first; i < tile->class_ends[colour_class]; i += 1) {
        if (cannot_be_closer(&shape->segments[tile->order[i]], point, __builtin_fabs(best.squared))) {
            continue;
        }
        candidate = segment_hit(shape, tile->order[i], point);
        if (is_closer(&candidate, &best)) {
            best = candidate;
        }
    }
    return best;
}

static struct msdf_hit closer_of(struct msdf_hit first, struct msdf_hit second)
{
    return is_closer(&second, &first) ? second : first;
}

void msdf_channel_hits(const struct msdf_shape *shape, const struct msdf_tile *tile, struct msdf_point point,
                       struct msdf_hit hits[hit_count])
{
    struct msdf_hit classes[colour_classes], warm;
    int colour_class;
    for (colour_class = 0; colour_class < colour_classes; colour_class += 1) {
        classes[colour_class] = class_hit(shape, tile, colour_class, point);
    }
    warm = closer_of(classes[0], classes[1]);
    hits[0] = closer_of(warm, classes[3]);
    hits[1] = closer_of(warm, classes[2]);
    hits[2] = closer_of(closer_of(classes[0], classes[2]), classes[3]);
    hits[hit_nearest] = closer_of(hits[0], classes[2]);
}

static struct msdf_point prepared_end(const struct msdf_segment *segment)
{
    return segment->linear ? point_add(segment->points[0], segment->offset) : segment->points[2];
}

static struct msdf_point prepared_direction(const struct msdf_segment *segment, int at_end)
{
    if (segment->linear) {
        return point_sub(prepared_end(segment), segment->points[0]);
    }
    return at_end ? point_sub(segment->points[2], segment->points[1]) : point_sub(segment->points[1], segment->points[0]);
}

static int beyond_end(const struct msdf_segment *segment, int at_end, struct msdf_point point, double *pseudo)
{
    struct msdf_point direction = point_unit(prepared_direction(segment, at_end));
    struct msdf_point offset = point_sub(point, at_end ? prepared_end(segment) : segment->points[0]);
    double along = point_dot(offset, direction);
    if (at_end ? !(along > 0.0) : !(along < 0.0)) {
        return 0;
    }
    *pseudo = point_cross(offset, direction);
    return 1;
}

double msdf_pseudo_distance(const struct msdf_shape *shape, const struct msdf_hit *hit, struct msdf_point point)
{
    double pseudo;
    if (hit->segment < 0) {
        return __builtin_inf();
    }
    if ((hit->parameter < 0.0 || hit->parameter > 1.0) &&
        beyond_end(&shape->segments[hit->segment], hit->parameter > 1.0, point, &pseudo) &&
        pseudo * pseudo <= __builtin_fabs(hit->squared)) {
        return pseudo;
    }
    return hit->squared >= 0.0 ? __builtin_sqrt(hit->squared) : -__builtin_sqrt(-hit->squared);
}

static void add_crossing(struct msdf_tile *tile, double column, int step)
{
    tile->crossing_columns[tile->crossing_count] = column;
    tile->crossing_steps[tile->crossing_count] = (signed char)step;
    tile->crossing_count += 1;
}

static void linear_crossings(const struct msdf_segment *segment, struct msdf_tile *tile, double row)
{
    double rise = row - segment->points[0].vertical, height = segment->offset.vertical;
    if ((rise >= 0.0 && rise < height) || (rise >= height && rise < 0.0)) {
        add_crossing(tile, segment->points[0].horizontal + rise / height * segment->offset.horizontal, height > 0.0 ? 1 : -1);
    }
}

struct quad_scan {
    double columns[cubic_roots];
    int steps[cubic_roots];
    int total;
    int next_step;
};

static int lies_below(double value, double first, double second)
{
    return value < first || (value == first && value < second);
}

static void scan_start(const struct msdf_segment *segment, struct quad_scan *scan, double row)
{
    const struct msdf_point *points = segment->points;
    scan->total = 0;
    scan->next_step = row > points[0].vertical ? 1 : -1;
    scan->columns[0] = points[0].horizontal;
    if (points[0].vertical != row) {
        return;
    }
    if (lies_below(points[0].vertical, points[1].vertical, points[2].vertical)) {
        scan->steps[0] = 1;
        scan->total = 1;
    } else {
        scan->next_step = 1;
    }
}

static void scan_interior(const struct msdf_segment *segment, struct quad_scan *scan, double row)
{
    const struct msdf_point *points = segment->points;
    struct msdf_point lead = point_sub(points[1], points[0]);
    struct msdf_point bend = point_sub(point_sub(points[2], points[1]), lead);
    double roots[quadratic_roots], swap, root;
    int i;
    msdf_solve_quadratic(bend.vertical, 2.0 * lead.vertical, points[0].vertical - row, roots);
    if (roots[0] > roots[1]) {
        swap = roots[0];
        roots[0] = roots[1];
        roots[1] = swap;
    }
    for (i = 0; i < quadratic_roots && scan->total < quadratic_roots; i += 1) {
        root = roots[i];
        if (!(root >= 0.0 && root <= 1.0)) {
            continue;
        }
        scan->columns[scan->total] = points[0].horizontal + 2.0 * root * lead.horizontal + root * root * bend.horizontal;
        if ((double)scan->next_step * (lead.vertical + root * bend.vertical) >= 0.0) {
            scan->steps[scan->total] = scan->next_step;
            scan->next_step = -scan->next_step;
            scan->total += 1;
        }
    }
}

static void scan_end(const struct msdf_segment *segment, struct quad_scan *scan, double row)
{
    const struct msdf_point *points = segment->points;
    if (points[2].vertical != row) {
        return;
    }
    if (scan->next_step > 0 && scan->total > 0) {
        scan->total -= 1;
        scan->next_step = -1;
    }
    if (lies_below(points[2].vertical, points[1].vertical, points[0].vertical) && scan->total < quadratic_roots) {
        scan->columns[scan->total] = points[2].horizontal;
        if (scan->next_step < 0) {
            scan->steps[scan->total] = -1;
            scan->next_step = 1;
            scan->total += 1;
        }
    }
}

static void scan_finish(const struct msdf_segment *segment, struct quad_scan *scan, double row)
{
    const struct msdf_point *points = segment->points;
    if (scan->next_step == (row >= points[2].vertical ? 1 : -1)) {
        return;
    }
    if (scan->total > 0) {
        scan->total -= 1;
        return;
    }
    if (__builtin_fabs(points[2].vertical - row) < __builtin_fabs(points[0].vertical - row)) {
        scan->columns[0] = points[2].horizontal;
    }
    scan->steps[0] = scan->next_step;
    scan->total = 1;
}

static void quad_crossings(const struct msdf_segment *segment, struct msdf_tile *tile, double row)
{
    struct quad_scan scan;
    int i;
    scan_start(segment, &scan, row);
    scan_interior(segment, &scan, row);
    scan_end(segment, &scan, row);
    scan_finish(segment, &scan, row);
    for (i = 0; i < scan.total; i += 1) {
        add_crossing(tile, scan.columns[i], scan.steps[i]);
    }
}

void msdf_row_crossings(const struct msdf_shape *shape, struct msdf_tile *tile, double row)
{
    const struct msdf_segment *segment;
    int i;
    tile->crossing_count = 0;
    for (i = 0; i < shape->segment_count; i += 1) {
        segment = &shape->segments[i];
        if (segment->linear) {
            linear_crossings(segment, tile, row);
        } else {
            quad_crossings(segment, tile, row);
        }
    }
}

#include "internal.h"

enum { scan_first = 0, scan_second = 1 };

struct quad_scan {
    double columns[cubic_roots];
    int32_t steps[cubic_roots];
    int32_t total;
    int32_t next_step;
};

static void add_crossing(struct msdf_tile *tile, double column, int32_t step) {
    if (tile->crossing_count >= msdf_crossing_capacity) {
        return;
    }
    tile->crossing_columns[tile->crossing_count] = column;
    tile->crossing_steps[tile->crossing_count] = step;
    tile->crossing_count++;
}

static void linear_crossings(const struct msdf_segment *segment, struct msdf_tile *tile, double row) {
    double rise = row - segment->points[point_first].vertical;
    double height = segment->offset.vertical;
    if ((rise >= 0.0 && rise < height) || (rise >= height && rise < 0.0)) {
        add_crossing(tile, segment->points[point_first].horizontal + rise / height * segment->offset.horizontal, height > 0.0 ? 1 : -1);
    }
}

static bool lies_below(double value, double first, double second) {
    return value < first || (value == first && value < second);
}

static void scan_start(const struct msdf_segment *segment, struct quad_scan *scan, double row) {
    const struct msdf_point *points = segment->points;
    scan->total = 0;
    scan->next_step = row > points[point_first].vertical ? 1 : -1;
    scan->columns[scan_first] = points[point_first].horizontal;
    if (points[point_first].vertical != row) {
        return;
    }
    if (lies_below(points[point_first].vertical, points[point_second].vertical, points[point_third].vertical)) {
        scan->steps[scan_first] = 1;
        scan->total = 1;
    } else {
        scan->next_step = 1;
    }
}

static void scan_root(const struct msdf_segment *segment, struct quad_scan *scan, double root) {
    const struct msdf_point *points = segment->points;
    struct msdf_point lead = point_sub(points[point_second], points[point_first]);
    struct msdf_point bend = point_sub(point_sub(points[point_third], points[point_second]), lead);
    scan->columns[scan->total] = points[point_first].horizontal + unit_twice * root * lead.horizontal + root * root * bend.horizontal;
    if ((double)scan->next_step * (lead.vertical + root * bend.vertical) >= 0.0) {
        scan->steps[scan->total] = scan->next_step;
        scan->next_step = -scan->next_step;
        scan->total++;
    }
}

static void scan_interior(const struct msdf_segment *segment, struct quad_scan *scan, double row) {
    const struct msdf_point *points = segment->points;
    struct msdf_point lead = point_sub(points[point_second], points[point_first]);
    struct msdf_point bend = point_sub(point_sub(points[point_third], points[point_second]), lead);
    double roots[quadratic_roots];
    msdf_solve_quadratic(bend.vertical, unit_twice * lead.vertical, points[point_first].vertical - row, roots);
    if (roots[scan_first] > roots[scan_second]) {
        double swap = roots[scan_first];
        roots[scan_first] = roots[scan_second];
        roots[scan_second] = swap;
    }
    for (int32_t index = 0; index < quadratic_roots && scan->total < quadratic_roots; index++) {
        if (roots[index] >= 0.0 && roots[index] <= 1.0) {
            scan_root(segment, scan, roots[index]);
        }
    }
}

static void scan_end(const struct msdf_segment *segment, struct quad_scan *scan, double row) {
    const struct msdf_point *points = segment->points;
    if (points[point_third].vertical != row) {
        return;
    }
    if (scan->next_step > 0 && scan->total > 0) {
        scan->total--;
        scan->next_step = -1;
    }
    if (lies_below(points[point_third].vertical, points[point_second].vertical, points[point_first].vertical) && scan->total < quadratic_roots) {
        scan->columns[scan->total] = points[point_third].horizontal;
        if (scan->next_step < 0) {
            scan->steps[scan->total] = -1;
            scan->next_step = 1;
            scan->total++;
        }
    }
}

static void scan_finish(const struct msdf_segment *segment, struct quad_scan *scan, double row) {
    const struct msdf_point *points = segment->points;
    if (scan->next_step == (row >= points[point_third].vertical ? 1 : -1)) {
        return;
    }
    if (scan->total > 0) {
        scan->total--;
        return;
    }
    if (__builtin_fabs(points[point_third].vertical - row) < __builtin_fabs(points[point_first].vertical - row)) {
        scan->columns[scan_first] = points[point_third].horizontal;
    }
    scan->steps[scan_first] = scan->next_step;
    scan->total = 1;
}

static void quad_crossings(const struct msdf_segment *segment, struct msdf_tile *tile, double row) {
    struct quad_scan scan;
    scan_start(segment, &scan, row);
    scan_interior(segment, &scan, row);
    scan_end(segment, &scan, row);
    scan_finish(segment, &scan, row);
    for (int32_t index = 0; index < scan.total; index++) {
        add_crossing(tile, scan.columns[index], scan.steps[index]);
    }
}

void msdf_row_crossings(const struct msdf_shape *shape, struct msdf_tile *tile, double row) {
    tile->crossing_count = 0;
    for (int32_t index = 0; index < shape->segment_count; index++) {
        const struct msdf_segment *segment = &shape->segments[index];
        if (segment->linear) {
            linear_crossings(segment, tile, row);
        } else {
            quad_crossings(segment, tile, row);
        }
    }
}

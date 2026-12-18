#include "text/glyph/glyph.h"

enum { bound_left = 0, bound_bottom = 1, bound_right = 2, bound_top = 3, bound_count = 4 };

static const double half = 0.5;
static const double halving = 2.0;

void glyph_open(struct glyph_job *job, const struct font_face *face, double glyph_pixels, double range) {
    job->face = face;
    job->glyph_pixels = glyph_pixels;
    job->range = range;
    job->units_per_em = (double)face->units_per_em;
}

static void outline_bounds(const struct font_outline *outline, int32_t bounds[bound_count]) {
    bounds[bound_left] = outline->columns[0];
    bounds[bound_right] = outline->columns[0];
    bounds[bound_bottom] = outline->rows[0];
    bounds[bound_top] = outline->rows[0];
    for (uint32_t index = 1; index < outline->point_count; index++) {
        int32_t column = outline->columns[index];
        int32_t row = outline->rows[index];
        bounds[bound_left] = column < bounds[bound_left] ? column : bounds[bound_left];
        bounds[bound_right] = column > bounds[bound_right] ? column : bounds[bound_right];
        bounds[bound_bottom] = row < bounds[bound_bottom] ? row : bounds[bound_bottom];
        bounds[bound_top] = row > bounds[bound_top] ? row : bounds[bound_top];
    }
}

static void place_tile(struct glyph_job *job, const int32_t bounds[bound_count]) {
    double scale = job->glyph_pixels / job->units_per_em;
    double margin = job->range / halving;
    struct glyph_box *box = &job->box;
    box->width = msdf_whole(msdf_ceiling(((double)bounds[bound_right] - (double)bounds[bound_left]) * scale + job->range));
    box->height = msdf_whole(msdf_ceiling(((double)bounds[bound_top] - (double)bounds[bound_bottom]) * scale + job->range));
    job->translation.horizontal = margin - (double)bounds[bound_left] * scale;
    job->translation.vertical = margin - (double)bounds[bound_bottom] * scale;
    box->plane_left = (double)bounds[bound_left] / job->units_per_em - margin / job->glyph_pixels;
    box->plane_bottom = (double)bounds[bound_bottom] / job->units_per_em - margin / job->glyph_pixels;
    box->plane_right = box->plane_left + (double)box->width / job->glyph_pixels;
    box->plane_top = box->plane_bottom + (double)box->height / job->glyph_pixels;
}

bool glyph_measure(struct glyph_job *job, uint32_t glyph) {
    struct glyph_box *box = &job->box;
    *box = (struct glyph_box){.advance = font_advance(job->face, glyph)};
    if (!font_read_outline(job->face, glyph, &job->outline)) {
        return false;
    }
    if (job->outline.point_count == 0) {
        return true;
    }
    int32_t bounds[bound_count];
    outline_bounds(&job->outline, bounds);
    if (bounds[bound_right] <= bounds[bound_left] || bounds[bound_top] <= bounds[bound_bottom]) {
        return true;
    }
    box->inked = true;
    place_tile(job, bounds);
    return true;
}

struct contour_walk {
    struct msdf_shape *shape;
    const struct font_outline *outline;
    uint32_t first;
    uint32_t count;
    struct msdf_point control;
    bool was_off;
};

static struct msdf_point point_at(const struct contour_walk *walk, uint32_t index) {
    uint32_t point = walk->first + index;
    struct msdf_point result = {(double)walk->outline->columns[point], (double)walk->outline->rows[point]};
    return result;
}

static struct msdf_point midpoint(const struct contour_walk *walk, uint32_t before, uint32_t after) {
    const struct font_outline *outline = walk->outline;
    int32_t columns = outline->columns[walk->first + before] + outline->columns[walk->first + after];
    int32_t rows = outline->rows[walk->first + before] + outline->rows[walk->first + after];
    struct msdf_point result = {(double)columns * half, (double)rows * half};
    return result;
}

static bool on_curve(const struct contour_walk *walk, uint32_t index) {
    return walk->outline->on_curve[walk->first + index];
}

static void walk_point(struct contour_walk *walk, uint32_t index, uint32_t control_index) {
    struct msdf_point point = point_at(walk, index);
    if (!on_curve(walk, index)) {
        if (walk->was_off) {
            msdf_shape_quad(walk->shape, walk->control, midpoint(walk, control_index, index));
        }
        walk->control = point;
        walk->was_off = true;
        return;
    }
    if (walk->was_off) {
        msdf_shape_quad(walk->shape, walk->control, point);
    } else {
        msdf_shape_line(walk->shape, point);
    }
    walk->was_off = false;
}

static uint32_t walk_start(struct contour_walk *walk, struct msdf_point *start) {
    if (on_curve(walk, 0) || walk->count == 1) {
        *start = point_at(walk, 0);
        return on_curve(walk, 0) ? 1 : walk->count;
    }
    if (!on_curve(walk, 1)) {
        *start = midpoint(walk, 0, 1);
        return 1;
    }
    *start = point_at(walk, 1);
    return 1 + 1;
}

static void walk_close(struct contour_walk *walk, struct msdf_point start, uint32_t control_index) {
    if (!on_curve(walk, 0)) {
        if (walk->was_off) {
            msdf_shape_quad(walk->shape, walk->control, midpoint(walk, control_index, 0));
        }
        msdf_shape_quad(walk->shape, point_at(walk, 0), start);
        return;
    }
    if (walk->was_off) {
        msdf_shape_quad(walk->shape, walk->control, start);
    } else {
        msdf_shape_line(walk->shape, start);
    }
}

static void walk_contour(struct contour_walk *walk) {
    struct msdf_point start;
    uint32_t next = walk_start(walk, &start);
    uint32_t control_index = 0;
    msdf_shape_move(walk->shape, start);
    walk->was_off = false;
    for (uint32_t index = next; index < walk->count; index++) {
        walk_point(walk, index, control_index);
        control_index = on_curve(walk, index) ? control_index : index;
    }
    walk_close(walk, start, control_index);
}

static bool feed_outline(struct glyph_job *job) {
    struct contour_walk walk = {.shape = &job->shape, .outline = &job->outline};
    uint32_t first = 0;
    for (uint32_t contour = 0; contour < job->outline.contour_count; contour++) {
        uint32_t last = job->outline.ends[contour];
        if (last < first || last >= job->outline.point_count) {
            return false;
        }
        walk.first = first;
        walk.count = last - first + 1;
        walk_contour(&walk);
        first = last + 1;
    }
    return msdf_shape_finish(&job->shape);
}

bool glyph_render(struct glyph_job *job, uint8_t *pixels, int32_t stride) {
    if (!job->box.inked) {
        return false;
    }
    msdf_shape_reset(&job->shape, job->glyph_pixels / job->units_per_em, job->translation);
    if (!feed_outline(job)) {
        return false;
    }
    job->tile.width = job->box.width;
    job->tile.height = job->box.height;
    job->tile.range = job->range;
    return msdf_generate(&job->shape, &job->tile, pixels, stride);
}

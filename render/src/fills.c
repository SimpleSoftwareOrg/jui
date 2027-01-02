#include "render/src/internal.h"

enum fill_corner { corner_left = 0, corner_right, corner_top_left, corner_top_right, corner_bottom_left, corner_bottom_right, corner_count };

enum fill_constants { halves = 2 };

struct fill_strip {
    float left;
    float right;
    float tops[render_fill_points];
    float bottoms[render_fill_points];
    uint32_t count;
};

struct fill_job {
    struct render_list *list;
    const struct render_path *path;
    const struct render_paint *paint;
};

static float lower(float first, float second) {
    return first < second ? first : second;
}

static float upper(float first, float second) {
    return first > second ? first : second;
}

static void trapezoid_rect(const float *corners, uint32_t sides, float *rect) {
    float margin = list_pixels(render_subpixels);
    float left = corners[corner_left] - ((sides & render_code_left_side) != 0 ? margin : 0.0f);
    float right = corners[corner_right] + ((sides & render_code_right_side) != 0 ? margin : 0.0f);
    float top = lower(corners[corner_top_left], corners[corner_top_right]) - margin;
    float bottom = upper(corners[corner_bottom_left], corners[corner_bottom_right]) + margin;
    const float values[render_vector_size] = {left, top, right - left, bottom - top};
    list_set_vector(rect, values);
}

static bool emit(struct render_list *list, const float *corners, uint32_t sides, const struct render_paint *paint) {
    if (!(corners[corner_right] > corners[corner_left])) {
        return true;
    }
    float rect[render_vector_size];
    trapezoid_rect(corners, sides, rect);
    struct render_instance *instance = list_take(list, rect);
    if (instance == NULL) {
        return false;
    }
    const float params[render_vector_size] = {(float)render_kind_trapezoid, corners[corner_left], corners[corner_right], (float)sides};
    list_set_vector(instance->params, params);
    list_set_vector(instance->extra, &corners[corner_top_left]);
    list_set_paint(instance, list, paint);
    return true;
}

bool render_list_trapezoid(struct render_list *list, const struct render_trapezoid *trapezoid, const struct render_paint *paint) {
    float across = list_pixels(list->shift_left);
    float down = list_pixels(list->shift_top);
    const float corners[corner_count] = {list_pixels(trapezoid->left) + across,        list_pixels(trapezoid->right) + across,
                                         list_pixels(trapezoid->top_left) + down,      list_pixels(trapezoid->top_right) + down,
                                         list_pixels(trapezoid->bottom_left) + down,   list_pixels(trapezoid->bottom_right) + down};
    return emit(list, corners, trapezoid->sides, paint);
}

static float height_at(struct list_vector first, struct list_vector second, float across) {
    return first.down + (second.down - first.down) * ((across - first.across) / (second.across - first.across));
}

static void add_crossing(struct fill_strip *strip, struct list_vector first, struct list_vector second) {
    float top = height_at(first, second, strip->left);
    float bottom = height_at(first, second, strip->right);
    uint32_t place = strip->count;
    while (place > 0 && strip->tops[place - 1] + strip->bottoms[place - 1] > top + bottom) {
        strip->tops[place] = strip->tops[place - 1];
        strip->bottoms[place] = strip->bottoms[place - 1];
        place--;
    }
    strip->tops[place] = top;
    strip->bottoms[place] = bottom;
    strip->count++;
}

static void collect_crossings(struct fill_strip *strip, const struct render_list *list, const struct render_path *path) {
    strip->count = 0;
    for (uint32_t index = 0; index < path->count; index++) {
        struct list_vector first = list_point(list, render_path_point(path, index));
        struct list_vector second = list_point(list, render_path_point(path, (index + 1) % path->count));
        if (first.across > second.across) {
            struct list_vector swap = first;
            first = second;
            second = swap;
        }
        if (first.across <= strip->left && second.across >= strip->right && second.across > first.across) {
            add_crossing(strip, first, second);
        }
    }
}

static bool emit_strip(struct render_list *list, const struct fill_strip *strip, uint32_t sides, const struct render_paint *paint) {
    bool done = true;
    for (uint32_t pair = 0; pair + 1 < strip->count && done; pair += halves) {
        const float corners[corner_count] = {strip->left,           strip->right,           strip->tops[pair],
                                             strip->bottoms[pair],  strip->tops[pair + 1],  strip->bottoms[pair + 1]};
        done = emit(list, corners, sides, paint);
    }
    return done;
}

static struct list_vector corner_of(const struct fill_job *job, uint32_t index) {
    return list_point(job->list, render_path_point(job->path, index % job->path->count));
}

static bool crossing_column(const struct fill_job *job, uint32_t first, uint32_t second, float *column) {
    struct list_vector start = corner_of(job, first);
    struct list_vector end = corner_of(job, first + 1);
    struct list_vector other = corner_of(job, second);
    struct list_vector other_end = corner_of(job, second + 1);
    struct list_vector along = {end.across - start.across, end.down - start.down};
    struct list_vector across = {other_end.across - other.across, other_end.down - other.down};
    float turn = along.across * across.down - along.down * across.across;
    if (turn == 0.0f) {
        return false;
    }
    struct list_vector gap = {other.across - start.across, other.down - start.down};
    float mine = (gap.across * across.down - gap.down * across.across) / turn;
    float theirs = (gap.across * along.down - gap.down * along.across) / turn;
    *column = start.across + along.across * mine;
    return mine > 0.0f && mine < 1.0f && theirs > 0.0f && theirs < 1.0f;
}

static void consider(float candidate, float after, float *column, bool *found) {
    if (candidate > after && (!*found || candidate < *column)) {
        *column = candidate;
        *found = true;
    }
}

static bool next_column(const struct fill_job *job, float after, float *column) {
    bool found = false;
    float candidate = 0.0f;
    for (uint32_t index = 0; index < job->path->count; index++) {
        consider(corner_of(job, index).across, after, column, &found);
        for (uint32_t other = index + halves; other < job->path->count; other++) {
            if (crossing_column(job, index, other, &candidate)) {
                consider(candidate, after, column, &found);
            }
        }
    }
    return found;
}

static float first_column(const struct fill_job *job) {
    float column = list_point(job->list, render_path_point(job->path, 0)).across;
    for (uint32_t index = 1; index < job->path->count; index++) {
        column = lower(column, list_point(job->list, render_path_point(job->path, index)).across);
    }
    return column;
}

static uint32_t sides_of(const struct fill_job *job, float right, bool is_first) {
    float beyond = right;
    const uint32_t left_side = is_first ? render_code_left_side : 0u;
    return next_column(job, right, &beyond) ? left_side : left_side | render_code_right_side;
}

bool render_list_fill(struct render_list *list, const struct render_path *path, const struct render_paint *paint) {
    if (path->count > render_fill_points || path->count == 0) {
        list->refused += path->count > 0 ? 1u : 0u;
        return path->count == 0;
    }
    const struct fill_job job = {list, path, paint};
    const float first = first_column(&job);
    struct fill_strip strip = {.right = first};
    float last = first;
    bool done = true;
    for (bool more = next_column(&job, strip.right, &last); more && done; more = next_column(&job, strip.right, &last)) {
        const bool is_first = strip.right == first;
        strip.left = strip.right;
        strip.right = last;
        collect_crossings(&strip, list, path);
        done = emit_strip(list, &strip, sides_of(&job, last, is_first), paint);
    }
    return done;
}

struct area_job {
    struct render_list *list;
    const struct render_paint *paint;
    float base;
};

static bool area_part(const struct area_job *job, struct list_vector first, struct list_vector second, uint32_t sides) {
    bool above = first.down + second.down <= job->base + job->base;
    const float corners[corner_count] = {first.across,
                                         second.across,
                                         above ? first.down : job->base,
                                         above ? second.down : job->base,
                                         above ? job->base : first.down,
                                         above ? job->base : second.down};
    return emit(job->list, corners, sides, job->paint);
}

static bool area_span(const struct area_job *job, struct list_vector first, struct list_vector second, uint32_t sides) {
    float before = first.down - job->base;
    float after = second.down - job->base;
    if (before * after >= 0.0f) {
        return area_part(job, first, second, sides);
    }
    struct list_vector middle = {first.across + (second.across - first.across) * (before / (before - after)), job->base};
    return area_part(job, first, middle, sides & render_code_left_side) && area_part(job, middle, second, sides & render_code_right_side);
}

bool render_list_area(struct render_list *list, const struct render_path *path, int32_t baseline, const struct render_paint *paint) {
    const struct area_job job = {list, paint, list_pixels(baseline + list->shift_top)};
    bool done = true;
    for (uint32_t index = 0; index + 1 < path->count && done; index++) {
        struct list_vector first = list_point(list, render_path_point(path, index));
        struct list_vector second = list_point(list, render_path_point(path, index + 1));
        uint32_t sides = (index == 0 ? render_code_left_side : 0u) | (index + halves == path->count ? render_code_right_side : 0u);
        done = second.across > first.across ? area_span(&job, first, second, sides) : true;
    }
    return done;
}

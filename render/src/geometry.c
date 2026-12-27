#include "render/src/internal.h"

enum geometry_quadrant { quadrant_second = 1, quadrant_third = 2, quadrant_fourth = 3 };

struct list_vector list_point(const struct render_list *list, struct render_point point) {
    struct list_vector vector = {list_pixels(point.left + list->shift_left), list_pixels(point.top + list->shift_top)};
    return vector;
}

float list_length(struct list_vector vector) {
    return __builtin_sqrtf(vector.across * vector.across + vector.down * vector.down);
}

static float absolute(float value) {
    return value < 0.0f ? -value : value;
}

float list_diamond(struct list_vector direction) {
    float sum = absolute(direction.across) + absolute(direction.down);
    if (sum <= 0.0f) {
        return 0.0f;
    }
    float across = direction.across / sum;
    float down = direction.down / sum;
    if (down >= 0.0f) {
        return across >= 0.0f ? down : (float)quadrant_second - across;
    }
    return across < 0.0f ? (float)quadrant_third - down : (float)quadrant_fourth + across;
}

static int32_t lesser(int32_t first, int32_t second) {
    return first < second ? first : second;
}

static int32_t greater(int32_t first, int32_t second) {
    return first > second ? first : second;
}

struct render_area list_bounds(struct render_point first, struct render_point second, int32_t reach) {
    int32_t left = lesser(first.left, second.left) - reach;
    int32_t top = lesser(first.top, second.top) - reach;
    struct render_area area = {left, top, greater(first.left, second.left) + reach - left, greater(first.top, second.top) + reach - top};
    return area;
}

__attribute__((minsize)) void list_set_paint(struct render_instance *instance, const struct render_list *list, const struct render_paint *paint) {
    struct list_vector start = list_point(list, paint->start);
    struct list_vector end = list_point(list, paint->end);
    const float line[render_vector_size] = {start.across, start.down, end.across, end.down};
    list_set_vector(instance->radii, line);
    list_set_colour(instance->fill, paint->from);
    list_set_colour(instance->edge, paint->toward);
}

static int32_t unpacked(uint32_t value, const struct render_packing *packing) {
    int32_t whole = (int32_t)(value & render_packed_mask);
    return packing->divisor > 0 ? whole * packing->multiplier / packing->divisor : 0;
}

struct render_point render_path_point(const struct render_path *path, uint32_t index) {
    if (path->packed == NULL) {
        return path->points[index];
    }
    uint32_t value = path->packed[index];
    struct render_point point = {unpacked(value >> render_packed_shift, &path->packing), unpacked(value, &path->packing)};
    return point;
}

struct render_paint render_paint_solid(struct render_colour colour) {
    struct render_paint paint = {colour, colour, {0, 0}, {0, 0}};
    return paint;
}

#ifndef JUI_RENDER_SRC_INTERNAL_H
#define JUI_RENDER_SRC_INTERNAL_H

#include "render/render.h"

struct list_vector {
    float across;
    float down;
};

__attribute__((warn_unused_result)) float list_pixels(int32_t subpixels);

static inline void list_set_vector(float *vector, const float *values) {
    for (uint32_t index = 0; index < render_vector_size; index++) {
        vector[index] = values[index];
    }
}

void list_set_colour(uint8_t *target, struct render_colour colour);
void list_whole_surface(const struct render_list *list, float *vector);
void list_clip_vector(const struct render_area *area, float *vector);
void list_clip_within(struct render_list *list, const struct render_area *area, const float *base);
__attribute__((warn_unused_result)) struct render_instance *list_take(struct render_list *list, const float *rect);
__attribute__((warn_unused_result)) struct render_instance *list_next(struct render_list *list, const struct render_area *area);

__attribute__((warn_unused_result)) static inline struct list_vector list_point(const struct render_list *list, struct render_point point) {
    struct list_vector vector = {list_pixels(point.left + list->shift_left), list_pixels(point.top + list->shift_top)};
    return vector;
}

__attribute__((warn_unused_result)) float list_length(struct list_vector vector);
__attribute__((warn_unused_result)) float list_diamond(struct list_vector direction);
__attribute__((warn_unused_result)) struct render_area list_bounds(struct render_point first, struct render_point second, int32_t reach);
void list_set_paint(struct render_instance *instance, const struct render_list *list, const struct render_paint *paint);

#endif

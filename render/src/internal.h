#ifndef JUI_RENDER_SRC_INTERNAL_H
#define JUI_RENDER_SRC_INTERNAL_H

#include "render/render.h"

struct list_vector {
    float across;
    float down;
};

float list_pixels(int32_t subpixels);
void list_set_vector(float *vector, const float *values);
void list_set_colour(uint8_t *target, struct render_colour colour);
void list_whole_surface(const struct render_list *list, float *vector);
void list_clip_vector(const struct render_area *area, float *vector);
void list_clip_within(struct render_list *list, const struct render_area *area, const float *base);
struct render_instance *list_take(struct render_list *list, const float *rect);
struct render_instance *list_next(struct render_list *list, const struct render_area *area);
struct list_vector list_point(const struct render_list *list, struct render_point point);
float list_length(struct list_vector vector);
float list_diamond(struct list_vector direction);
struct render_area list_bounds(struct render_point first, struct render_point second, int32_t reach);
void list_set_paint(struct render_instance *instance, const struct render_list *list, const struct render_paint *paint);

#endif

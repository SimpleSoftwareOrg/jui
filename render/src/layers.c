#include "render/src/internal.h"

enum layer_constants { key_share = 2, ambient_shift = 1 };

static float larger(float first, float second) {
    return first > second ? first : second;
}

static float smaller(float first, float second) {
    return first < second ? first : second;
}

static void meet(float *vector, const float *other) {
    vector[render_left] = larger(vector[render_left], other[render_left]);
    vector[render_top] = larger(vector[render_top], other[render_top]);
    vector[render_right] = larger(smaller(vector[render_right], other[render_right]), vector[render_left]);
    vector[render_bottom] = larger(smaller(vector[render_bottom], other[render_bottom]), vector[render_top]);
}

void list_clip_within(struct render_list *list, const struct render_area *area, const float *base) {
    list_set_vector(list->clip, base);
    if (area == NULL) {
        return;
    }
    float part[render_vector_size];
    list_clip_vector(area, part);
    meet(list->clip, part);
}

static struct render_clip_level *push_level(struct render_list *list) {
    if (list->depth >= render_clip_depth) {
        list->refused++;
        return NULL;
    }
    struct render_clip_level *level = &list->levels[list->depth];
    list->depth++;
    list_set_vector(level->saved, list->clip);
    return level;
}

bool render_list_push_clip(struct render_list *list, const struct render_area *area) {
    struct render_clip_level *level = push_level(list);
    if (level == NULL) {
        return false;
    }
    list_set_vector(level->base, list->clip);
    float part[render_vector_size];
    list_clip_vector(area, part);
    meet(level->base, part);
    list_set_vector(list->clip, level->base);
    return true;
}

bool render_list_push_layer(struct render_list *list) {
    struct render_clip_level *level = push_level(list);
    if (level == NULL) {
        return false;
    }
    list_whole_surface(list, level->base);
    list_set_vector(list->clip, level->base);
    return true;
}

void render_list_pop_clip(struct render_list *list) {
    if (list->depth == 0 || list->depth > render_clip_depth) {
        return;
    }
    list->depth--;
    list_set_vector(list->clip, list->levels[list->depth].saved);
}

bool render_list_scrim(struct render_list *list, struct render_colour colour) {
    int32_t width = (int32_t)list->surface.width * render_subpixels;
    int32_t height = (int32_t)list->surface.height * render_subpixels;
    struct render_area whole = {-list->shift_left, -list->shift_top, width, height};
    struct render_box_style style = {{0, 0, 0, 0}, 0, colour, colour};
    return render_list_box(list, &whole, &style);
}

bool render_list_elevation(struct render_list *list, const struct render_area *area, const struct render_elevation_style *style) {
    if (style->level <= 0) {
        return true;
    }
    int32_t lift = style->level / key_share;
    struct render_colour soft = style->colour;
    soft.alpha >>= ambient_shift;
    struct render_shadow_style ambient = {style->radius, style->level, soft};
    struct render_shadow_style key = {style->radius, lift > 0 ? lift : 1, style->colour};
    struct render_area lower = {area->left, area->top + lift, area->width, area->height};
    return render_list_shadow(list, area, &ambient) && render_list_shadow(list, &lower, &key);
}

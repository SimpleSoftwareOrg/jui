#include "render/src/internal.h"

static const uint64_t digest_basis = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;
static const float subpixel_scale = 1.0f / (float)render_subpixels;
static const int32_t shadow_reach = 3;
static const int32_t halves = 2;
static const uint8_t opaque = 255;
static struct render_instance spare;

float list_pixels(int32_t subpixels) {
    return (float)subpixels * subpixel_scale;
}

static float pixels_of(int32_t subpixels) {
    return list_pixels(subpixels);
}

void list_set_vector(float *vector, const float *values) {
    for (uint32_t index = 0; index < render_vector_size; index++) {
        vector[index] = values[index];
    }
}

static void set_vector(float *vector, const float *values) {
    list_set_vector(vector, values);
}

void list_set_colour(uint8_t *target, struct render_colour colour) {
    target[render_red] = colour.red;
    target[render_green] = colour.green;
    target[render_blue] = colour.blue;
    target[render_alpha] = colour.alpha;
}

static void set_colour(uint8_t *target, struct render_colour colour) {
    list_set_colour(target, colour);
}

static void set_rect(float *vector, const struct render_area *area) {
    const float values[render_vector_size] = {pixels_of(area->left), pixels_of(area->top), pixels_of(area->width), pixels_of(area->height)};
    set_vector(vector, values);
}

static void set_params(float *vector, enum render_kind kind, float border, float scale) {
    const float values[render_vector_size] = {(float)kind, border, scale, 0.0f};
    set_vector(vector, values);
}

void list_whole_surface(const struct render_list *list, float *vector) {
    const float whole[render_vector_size] = {0.0f, 0.0f, (float)list->surface.width, (float)list->surface.height};
    set_vector(vector, whole);
}

void list_clip_vector(const struct render_area *area, float *vector) {
    float left = pixels_of(area->left);
    float top = pixels_of(area->top);
    const float part[render_vector_size] = {left, top, left + pixels_of(area->width), top + pixels_of(area->height)};
    set_vector(vector, part);
}

void render_list_clip(struct render_list *list, const struct render_area *area) {
    if (list->depth > 0 && list->depth <= render_clip_depth) {
        list_clip_within(list, area, list->levels[list->depth - 1].base);
        return;
    }
    if (area == NULL) {
        list_whole_surface(list, list->clip);
        return;
    }
    list_clip_vector(area, list->clip);
}

void render_list_shift(struct render_list *list, int32_t left, int32_t top) {
    list->shift_left = left;
    list->shift_top = top;
}

static int32_t larger(int32_t first, int32_t second) {
    return first > second ? first : second;
}

static int32_t smaller(int32_t first, int32_t second) {
    return first < second ? first : second;
}

struct render_area render_area_meet(const struct render_area *first, const struct render_area *second) {
    int32_t left = larger(first->left, second->left);
    int32_t top = larger(first->top, second->top);
    int32_t right = smaller(first->left + first->width, second->left + second->width);
    int32_t bottom = smaller(first->top + first->height, second->top + second->height);
    struct render_area meet = {left, top, larger(right - left, 0), larger(bottom - top, 0)};
    return meet;
}

bool render_list_above(const struct render_list *list, int32_t bottom) {
    return pixels_of(bottom + list->shift_top) <= list->clip[render_top];
}

bool render_list_below(const struct render_list *list, int32_t top) {
    return pixels_of(top + list->shift_top) >= list->clip[render_bottom];
}

void render_list_reset(struct render_list *list, struct render_instance *storage, uint32_t capacity, const struct render_surface *surface) {
    list->items = storage;
    list->count = 0;
    list->capacity = capacity;
    list->refused = 0;
    list->first = 0;
    list->total = 0;
    list->line = 0;
    list->next = (struct render_place){0, 0, 0, 0};
    list->surface = *surface;
    list->clear = (struct render_colour){0, 0, 0, 0};
    list->depth = 0;
    render_list_shift(list, 0, 0);
    render_list_clip(list, NULL);
}

void render_list_window(struct render_list *list, uint32_t first) {
    list->first = first;
}

void render_list_place(struct render_list *list, uint32_t step, uint32_t line, uint32_t byte) {
    if (list->total <= list->first + list->capacity) {
        list->next = (struct render_place){step, line, byte, list->total};
    }
}

bool render_list_filled(const struct render_list *list) {
    return list->first > 0 && list->refused > 0;
}

uint32_t render_list_after(const struct render_list *list) {
    uint32_t stored = list->first + list->count;
    return list->total > stored ? list->total - stored : 0;
}

static struct render_instance *slot_of(struct render_list *list) {
    uint32_t index = list->total;
    list->total++;
    if (index < list->first) {
        return &spare;
    }
    if (list->count >= list->capacity) {
        list->refused++;
        return &spare;
    }
    struct render_instance *instance = &list->items[list->count];
    list->count++;
    return instance;
}

struct render_instance *list_take(struct render_list *list, const float *rect) {
    if (!(rect[render_width] > 0.0f) || !(rect[render_height] > 0.0f)) {
        return NULL;
    }
    struct render_instance *instance = slot_of(list);
    *instance = (struct render_instance){0};
    set_vector(instance->rect, rect);
    set_vector(instance->clip, list->clip);
    return instance;
}

struct render_instance *list_next(struct render_list *list, const struct render_area *area) {
    if (area->width <= 0 || area->height <= 0) {
        return NULL;
    }
    struct render_area shifted = {area->left + list->shift_left, area->top + list->shift_top, area->width, area->height};
    float rect[render_vector_size];
    set_rect(rect, &shifted);
    return list_take(list, rect);
}

static float clamped_radius(int32_t radius, const struct render_area *area) {
    int32_t shorter = area->width < area->height ? area->width : area->height;
    int32_t limit = shorter / halves;
    if (radius < 0) {
        return 0.0f;
    }
    return pixels_of(radius < limit ? radius : limit);
}

static void round_corners(struct render_instance *instance, const int32_t *radii, const struct render_area *area) {
    for (uint32_t index = 0; index < render_corner_count; index++) {
        instance->radii[index] = clamped_radius(radii[index], area);
    }
}

static struct render_instance *coloured(struct render_list *list, const struct render_area *area, enum render_kind kind, struct render_colour colour) {
    struct render_instance *instance = list_next(list, area);
    if (instance != NULL) {
        set_params(instance->params, kind, 0.0f, 0.0f);
        set_colour(instance->fill, colour);
        set_colour(instance->edge, colour);
    }
    return instance;
}

bool render_list_box(struct render_list *list, const struct render_area *area, const struct render_box_style *style) {
    struct render_instance *instance = coloured(list, area, render_kind_box, style->fill);
    if (instance == NULL) {
        return false;
    }
    round_corners(instance, style->radii, area);
    if (style->border_width > 0) {
        instance->params[render_param_border] = pixels_of(style->border_width);
        set_colour(instance->edge, style->border);
    }
    return true;
}

static struct render_area shadow_reach_area(const struct render_area *area, int32_t sigma) {
    int32_t reach = shadow_reach * sigma + render_subpixels;
    struct render_area wider = {area->left - reach, area->top - reach, area->width + reach + reach, area->height + reach + reach};
    return wider;
}

bool render_list_shadow(struct render_list *list, const struct render_area *area, const struct render_shadow_style *style) {
    if (style->sigma <= 0) {
        struct render_box_style box = {{style->radius, style->radius, style->radius, style->radius}, 0, style->colour, style->colour};
        return render_list_box(list, area, &box);
    }
    struct render_area wider = shadow_reach_area(area, style->sigma);
    struct render_instance *instance = coloured(list, &wider, render_kind_shadow, style->colour);
    if (instance == NULL) {
        return false;
    }
    const int32_t radii[render_corner_count] = {style->radius, style->radius, style->radius, style->radius};
    round_corners(instance, radii, area);
    instance->params[render_param_scale] = pixels_of(style->sigma);
    struct render_area shape = {area->left + list->shift_left, area->top + list->shift_top, area->width, area->height};
    set_rect(instance->extra, &shape);
    return true;
}

static void set_texture_rect(float *vector, const struct render_area *texels, const struct render_surface *surface) {
    float across = 1.0f / (float)surface->atlas_width;
    float down = 1.0f / (float)surface->atlas_height;
    const float values[render_vector_size] = {(float)texels->left * across, (float)texels->top * down,
                                              (float)(texels->left + texels->width) * across, (float)(texels->top + texels->height) * down};
    set_vector(vector, values);
}

static bool beside_clip(const struct render_list *list, const struct render_area *area) {
    int32_t left = area->left + list->shift_left;
    return pixels_of(left) >= list->clip[render_right] || pixels_of(left + area->width) <= list->clip[render_left];
}

static struct render_instance *textured(struct render_list *list, const struct render_area *area, const struct render_area *texels,
                                        enum render_kind kind, struct render_colour colour) {
    if (list->surface.atlas_width == 0 || list->surface.atlas_height == 0) {
        return NULL;
    }
    struct render_instance *instance = coloured(list, area, kind, colour);
    if (instance != NULL) {
        set_texture_rect(instance->extra, texels, &list->surface);
    }
    return instance;
}

bool render_list_glyph(struct render_list *list, const struct render_area *area, const struct render_glyph_style *style) {
    struct render_instance *instance = beside_clip(list, area) ? NULL : textured(list, area, &style->texels, render_kind_glyph, style->colour);
    if (instance == NULL) {
        return false;
    }
    instance->params[render_param_scale] = pixels_of(style->range);
    return true;
}

bool render_list_image(struct render_list *list, const struct render_area *area, const struct render_image_style *style) {
    const struct render_colour tint = {opaque, opaque, opaque, style->opacity};
    struct render_instance *instance = textured(list, area, &style->texels, render_kind_image, tint);
    if (instance == NULL) {
        return false;
    }
    round_corners(instance, style->radii, area);
    instance->params[render_param_picture] = (float)style->picture;
    return true;
}

uint64_t render_digest(uint64_t digest, const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        digest = (digest ^ bytes[index]) * digest_prime;
    }
    return digest;
}

uint64_t render_list_digest(const struct render_list *list) {
    const uint8_t *bytes = (const uint8_t *)list->items;
    return render_digest(digest_basis, bytes, (size_t)list->count * sizeof(struct render_instance));
}

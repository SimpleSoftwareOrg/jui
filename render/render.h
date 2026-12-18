#ifndef JUI_RENDER_RENDER_H
#define JUI_RENDER_RENDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum render_constants {
    render_subpixels = 64,
    render_corner_count = 4,
    render_vector_size = 4,
    render_colour_size = 4
};

enum render_kind { render_kind_box = 0, render_kind_shadow = 1, render_kind_glyph = 2, render_kind_image = 3 };

enum render_slot {
    render_left = 0,
    render_top = 1,
    render_width = 2,
    render_height = 3,
    render_right = 2,
    render_bottom = 3,
    render_param_kind = 0,
    render_param_border = 1,
    render_param_scale = 2,
    render_red = 0,
    render_green = 1,
    render_blue = 2,
    render_alpha = 3,
    render_colour_channels = 3
};

struct render_instance {
    float rect[render_vector_size];
    float radii[render_vector_size];
    float params[render_vector_size];
    float extra[render_vector_size];
    float clip[render_vector_size];
    uint8_t fill[render_colour_size];
    uint8_t edge[render_colour_size];
};

enum render_layout { render_instance_bytes = 88 };

_Static_assert(sizeof(struct render_instance) == render_instance_bytes, "the instance layout is shared with quad.wgsl and the Vulkan pipeline");

struct render_area {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
};

struct render_colour {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
};

struct render_box_style {
    int32_t radii[render_corner_count];
    int32_t border_width;
    struct render_colour fill;
    struct render_colour border;
};

struct render_shadow_style {
    int32_t radius;
    int32_t sigma;
    struct render_colour colour;
};

struct render_glyph_style {
    struct render_area texels;
    int32_t range;
    struct render_colour colour;
};

struct render_image_style {
    struct render_area texels;
    int32_t radii[render_corner_count];
    uint8_t opacity;
};

struct render_surface {
    uint32_t width;
    uint32_t height;
    uint32_t atlas_width;
    uint32_t atlas_height;
};

struct render_atlas {
    const uint8_t *texels;
    uint32_t width;
    uint32_t height;
};

struct render_list {
    struct render_instance *items;
    uint32_t count;
    uint32_t capacity;
    uint32_t refused;
    struct render_surface surface;
    float clip[render_vector_size];
    int32_t shift_left;
    int32_t shift_top;
};

void render_list_reset(struct render_list *list, struct render_instance *storage, uint32_t capacity, const struct render_surface *surface);
void render_list_clip(struct render_list *list, const struct render_area *area);
void render_list_shift(struct render_list *list, int32_t left, int32_t top);
struct render_area render_area_meet(const struct render_area *first, const struct render_area *second);
bool render_list_box(struct render_list *list, const struct render_area *area, const struct render_box_style *style);
bool render_list_shadow(struct render_list *list, const struct render_area *area, const struct render_shadow_style *style);
bool render_list_glyph(struct render_list *list, const struct render_area *area, const struct render_glyph_style *style);
bool render_list_image(struct render_list *list, const struct render_area *area, const struct render_image_style *style);
uint64_t render_digest(uint64_t digest, const uint8_t *bytes, size_t count);
uint64_t render_list_digest(const struct render_list *list);

#endif

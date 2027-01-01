#ifndef JUI_RENDER_RENDER_H
#define JUI_RENDER_RENDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum render_constants {
    render_subpixels = 64,
    render_corner_count = 4,
    render_vector_size = 4,
    render_colour_size = 4,
    render_clip_depth = 8,
    render_fill_points = 32,
    render_turn = 65536,
    render_miter_limit = 4
};

enum render_kind {
    render_kind_box = 0,
    render_kind_shadow = 1,
    render_kind_glyph = 2,
    render_kind_image = 3,
    render_kind_segment = 4,
    render_kind_trapezoid = 5,
    render_kind_arc = 6
};

enum render_packed { render_packed_shift = 16, render_packed_mask = 65535 };

enum render_cap { render_cap_butt = 0, render_cap_round = 1, render_cap_square = 2 };

enum render_join { render_join_miter = 0, render_join_round = 1, render_join_bevel = 2 };

enum render_code {
    render_code_join_shift = 2,
    render_code_start_joint = 16,
    render_code_end_joint = 32,
    render_code_left_side = 1,
    render_code_right_side = 2,
    render_code_part_wedge = 0,
    render_code_part_reflex = 1,
    render_code_part_whole = 2
};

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
    render_param_picture = 3,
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
    uint32_t picture;
    struct render_area texels;
    int32_t radii[render_corner_count];
    uint8_t opacity;
};

struct render_point {
    int32_t left;
    int32_t top;
};

struct render_packing {
    int32_t multiplier;
    int32_t divisor;
};

struct render_path {
    const struct render_point *points;
    uint32_t count;
    bool closed;
    const uint32_t *packed;
    struct render_packing packing;
};

struct render_stroke_style {
    int32_t width;
    int32_t dash;
    int32_t gap;
    int32_t phase;
    uint32_t cap;
    uint32_t join;
    struct render_colour colour;
};

struct render_paint {
    struct render_colour from;
    struct render_colour toward;
    struct render_point start;
    struct render_point end;
};

struct render_trapezoid {
    int32_t left;
    int32_t right;
    int32_t top_left;
    int32_t top_right;
    int32_t bottom_left;
    int32_t bottom_right;
    uint32_t sides;
};

struct render_arc_style {
    struct render_point centre;
    int32_t outer;
    int32_t inner;
    int32_t start;
    int32_t sweep;
    struct render_colour colour;
};

struct render_elevation_style {
    int32_t radius;
    int32_t level;
    struct render_colour colour;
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

struct render_picture {
    uint32_t number;
    struct render_atlas page;
};

struct render_clip_level {
    float base[render_vector_size];
    float saved[render_vector_size];
};

struct render_place {
    uint32_t step;
    uint32_t line;
    uint32_t byte;
    uint32_t before;
};

struct render_list {
    struct render_instance *items;
    uint32_t count;
    uint32_t capacity;
    uint32_t refused;
    uint32_t first;
    uint32_t total;
    struct render_place next;
    uint32_t line;
    struct render_surface surface;
    struct render_colour clear;
    float clip[render_vector_size];
    int32_t shift_left;
    int32_t shift_top;
    struct render_clip_level levels[render_clip_depth];
    uint32_t depth;
};

void render_list_reset(struct render_list *list, struct render_instance *storage, uint32_t capacity, const struct render_surface *surface);
void render_list_window(struct render_list *list, uint32_t first);
void render_list_place(struct render_list *list, uint32_t step, uint32_t line, uint32_t byte);
__attribute__((warn_unused_result)) bool render_list_filled(const struct render_list *list);
__attribute__((warn_unused_result)) uint32_t render_list_after(const struct render_list *list);
void render_list_clip(struct render_list *list, const struct render_area *area);
void render_list_shift(struct render_list *list, int32_t left, int32_t top);
__attribute__((warn_unused_result)) bool render_list_above(const struct render_list *list, int32_t bottom);
__attribute__((warn_unused_result)) bool render_list_below(const struct render_list *list, int32_t top);
__attribute__((warn_unused_result)) struct render_area render_area_meet(const struct render_area *first, const struct render_area *second);
__attribute__((warn_unused_result)) bool render_list_box(struct render_list *list, const struct render_area *area,
                                                         const struct render_box_style *style);
__attribute__((warn_unused_result)) bool render_list_shadow(struct render_list *list, const struct render_area *area,
                                                            const struct render_shadow_style *style);
__attribute__((warn_unused_result)) bool render_list_glyph(struct render_list *list, const struct render_area *area,
                                                           const struct render_glyph_style *style);
__attribute__((warn_unused_result)) bool render_list_image(struct render_list *list, const struct render_area *area,
                                                           const struct render_image_style *style);
__attribute__((warn_unused_result)) bool render_list_stroke(struct render_list *list, const struct render_path *path,
                                                            const struct render_stroke_style *style);
__attribute__((warn_unused_result)) bool render_list_trapezoid(struct render_list *list, const struct render_trapezoid *trapezoid,
                                                               const struct render_paint *paint);
__attribute__((warn_unused_result)) bool render_list_fill(struct render_list *list, const struct render_path *path,
                                                          const struct render_paint *paint);
__attribute__((warn_unused_result)) bool render_list_area(struct render_list *list, const struct render_path *path, int32_t baseline,
                                                          const struct render_paint *paint);
__attribute__((warn_unused_result)) bool render_list_arc(struct render_list *list, const struct render_arc_style *style);
__attribute__((warn_unused_result)) bool render_list_scrim(struct render_list *list, struct render_colour colour);
__attribute__((warn_unused_result)) bool render_list_elevation(struct render_list *list, const struct render_area *area,
                                                               const struct render_elevation_style *style);
__attribute__((warn_unused_result)) bool render_list_push_clip(struct render_list *list, const struct render_area *area);
__attribute__((warn_unused_result)) bool render_list_push_layer(struct render_list *list);
void render_list_pop_clip(struct render_list *list);
__attribute__((warn_unused_result)) struct render_paint render_paint_solid(struct render_colour colour);
__attribute__((warn_unused_result)) struct render_point render_path_point(const struct render_path *path, uint32_t index);
__attribute__((warn_unused_result)) uint64_t render_digest(uint64_t digest, const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint64_t render_list_digest(const struct render_list *list);

#endif

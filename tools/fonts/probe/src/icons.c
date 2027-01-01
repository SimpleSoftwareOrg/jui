#include "tools/fonts/chunks/icons_material.h"
#include "icons/icons.h"
#include "internal.h"
#include "render/raster/raster.h"

enum {
    atlas_side = 512,
    instance_capacity = 512,
    size_count = 3,
    columns = 12,
    sheet_width = 720,
    sheet_height = 640,
    margin = 8,
    pixel = 64,
    round_limit = 64,
    glyphs_per_round = 16
};

static uint8_t atlas_texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct font_face face;
static struct text_font font;
static struct render_instance storage[instance_capacity];
static struct render_list list;
static const int32_t sizes[size_count] = {16, 24, 48};
static const struct render_colour ink = {20, 24, 32, 255};

static uint32_t draw_row(struct text_canvas *canvas, int32_t size, int32_t top) {
    uint32_t missing = 0;
    int32_t step = size + margin;
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        int32_t column = (int32_t)(icon % columns);
        int32_t row = (int32_t)(icon / columns);
        struct icons_mark mark = {icon, (margin + column * step) * pixel, (top + row * step) * pixel, size * pixel, ink};
        missing += icons_draw(canvas, &font, mark);
    }
    return missing;
}

static uint32_t draw_sheet(void) {
    struct render_surface surface = {sheet_width, sheet_height, atlas_side, atlas_side};
    render_list_reset(&list, storage, instance_capacity, &surface);
    struct text_canvas canvas = {.list = &list, .atlas = &atlas};
    uint32_t missing = 0;
    int32_t top = margin;
    for (uint32_t index = 0; index < size_count; index++) {
        missing += draw_row(&canvas, sizes[index], top);
        top += (sizes[index] + margin) * ((icons_count + columns - 1) / columns);
    }
    return missing;
}

uint64_t probe_icons_digest(void) {
    if (!font_open(&face, icons_material, (uint32_t)icons_material_len) || !text_atlas_reset(&atlas, atlas_texels, atlas_side)) {
        return 0;
    }
    font.count = 1;
    font.faces[0] = &face;
    font.atlas_faces[0] = text_atlas_add_face(&atlas, &face);
    uint32_t missing = draw_sheet();
    for (uint32_t round = 0; round < round_limit && missing != 0; round++) {
        (void)text_atlas_step(&atlas, glyphs_per_round);
        text_atlas_next_frame(&atlas);
        missing = draw_sheet();
    }
    struct render_atlas view = text_atlas_view(&atlas);
    return missing != 0 || list.refused != 0 ? 0 : raster_frame_digest(&list, &view);
}

#include "internal.h"

enum { tile_gutter = 1, red_byte = 0, green_byte = 1, blue_byte = 2, alpha_byte = 3, opaque = 255 };

static void set_texel(uint8_t *texel, uint8_t red, uint8_t green, uint8_t blue) {
    texel[red_byte] = red;
    texel[green_byte] = green;
    texel[blue_byte] = blue;
    texel[alpha_byte] = opaque;
}

static void widen_row(uint8_t *row, int32_t width) {
    set_texel(&row[width * text_atlas_texel_bytes], 0, 0, 0);
    for (int32_t column = width - 1; column >= 0; column--) {
        const uint8_t *packed = &row[column * msdf_channels];
        uint8_t red = packed[red_byte];
        uint8_t green = packed[green_byte];
        uint8_t blue = packed[blue_byte];
        set_texel(&row[column * text_atlas_texel_bytes], red, green, blue);
    }
}

static int32_t kept(int32_t start, int32_t length, int32_t side) {
    return start + length < side ? length + tile_gutter : length;
}

static void copy_tile(struct text_atlas *atlas, const struct text_atlas_upload *tile) {
    for (int32_t row = 0; row < tile->area.height; row++) {
        size_t target = ((size_t)(tile->area.top + row) * (size_t)atlas->side + (size_t)tile->area.left) * text_atlas_texel_bytes;
        const uint8_t *source = &tile->texels[(size_t)row * (size_t)tile->stride];
        for (int32_t byte = 0; byte < tile->area.width * text_atlas_texel_bytes; byte++) {
            atlas->texels[target + (size_t)byte] = source[byte];
        }
    }
}

static void grow_dirty(struct text_atlas *atlas, const struct render_area *area) {
    struct render_area *dirty = &atlas->dirty;
    if (dirty->width == 0) {
        *dirty = *area;
        return;
    }
    int32_t right = dirty->left + dirty->width > area->left + area->width ? dirty->left + dirty->width : area->left + area->width;
    int32_t bottom = dirty->top + dirty->height > area->top + area->height ? dirty->top + dirty->height : area->top + area->height;
    dirty->left = dirty->left < area->left ? dirty->left : area->left;
    dirty->top = dirty->top < area->top ? dirty->top : area->top;
    dirty->width = right - dirty->left;
    dirty->height = bottom - dirty->top;
}

static uint8_t *staging_in_shape(struct text_atlas *atlas) {
    return (uint8_t *)&atlas->job.shape;
}

static void hand_over(struct text_atlas *atlas, const struct render_area *texels, int32_t stride) {
    struct render_area area = {texels->left, texels->top, kept(texels->left, texels->width, atlas->side), kept(texels->top, texels->height, atlas->side)};
    atlas->upload = (struct text_atlas_upload){area, staging_in_shape(atlas), stride};
    if (atlas->texels == NULL) {
        atlas->pending = true;
        return;
    }
    copy_tile(atlas, &atlas->upload);
    grow_dirty(atlas, &area);
}

bool atlas_render_tile(struct text_atlas *atlas, const struct render_area *texels) {
    int32_t stride = (texels->width + tile_gutter) * text_atlas_texel_bytes;
    if (stride * (texels->height + tile_gutter) > text_atlas_staging_bytes || !glyph_render(&atlas->job, staging_in_shape(atlas), stride)) {
        return false;
    }
    for (int32_t row = 0; row < texels->height; row++) {
        widen_row(&staging_in_shape(atlas)[row * stride], texels->width);
    }
    for (int32_t column = 0; column <= texels->width; column++) {
        set_texel(&staging_in_shape(atlas)[texels->height * stride + column * text_atlas_texel_bytes], 0, 0, 0);
    }
    hand_over(atlas, texels, stride);
    return true;
}

#include "internal.h"

enum { tile_gutter = 1, red_byte = 0, green_byte = 1, blue_byte = 2, alpha_byte = 3, opaque = 255 };

static struct glyph_job shared_job;
static const struct text_atlas *holder;

struct glyph_job *atlas_job(void) {
    return &shared_job;
}

bool atlas_tile_waits(void) {
    return holder != NULL;
}

bool atlas_release(const struct text_atlas *atlas) {
    bool held = holder == atlas;
    holder = held ? NULL : holder;
    return held;
}

static void set_texel(uint8_t *texel, uint8_t red, uint8_t green, uint8_t blue) {
    texel[red_byte] = red;
    texel[green_byte] = green;
    texel[blue_byte] = blue;
    texel[alpha_byte] = opaque;
}

__attribute__((noinline)) static void widen_row(uint8_t *row, int32_t width) {
    set_texel(&row[width * text_atlas_texel_bytes], 0, 0, 0);
    for (int32_t column = width - 1; column >= 0; column--) {
        const uint8_t *packed = &row[column * msdf_channels];
        uint8_t red = packed[red_byte];
        uint8_t green = packed[green_byte];
        uint8_t blue = packed[blue_byte];
        set_texel(&row[column * text_atlas_texel_bytes], red, green, blue);
    }
}

static int32_t gutter_before(int32_t start) {
    return start > 0 ? tile_gutter : 0;
}

static struct render_area tile_area(const struct render_area *texels) {
    int32_t pad_left = gutter_before(texels->left);
    int32_t pad_top = gutter_before(texels->top);
    struct render_area area = {texels->left - pad_left, texels->top - pad_top, pad_left + texels->width + tile_gutter, pad_top + texels->height + tile_gutter};
    return area;
}

static void fill_row(uint8_t *row, int32_t width) {
    for (int32_t column = 0; column < width; column++) {
        set_texel(&row[column * text_atlas_texel_bytes], 0, 0, 0);
    }
}

static void fill_column(uint8_t *column, int32_t stride, int32_t height) {
    for (int32_t row = 0; row < height; row++) {
        set_texel(&column[(size_t)row * (size_t)stride], 0, 0, 0);
    }
}

static void fill_borders(uint8_t *staging, int32_t stride, const struct render_area *area, const struct render_area *texels) {
    int32_t pad_left = gutter_before(texels->left);
    int32_t pad_top = gutter_before(texels->top);
    uint8_t *rows = &staging[(size_t)pad_top * (size_t)stride];
    if (pad_top != 0) {
        fill_row(staging, area->width);
    }
    for (int32_t row = 0; row < texels->height; row++) {
        widen_row(&rows[(size_t)row * (size_t)stride + (size_t)pad_left * text_atlas_texel_bytes], texels->width);
    }
    if (pad_left != 0) {
        fill_column(rows, stride, texels->height);
    }
    fill_row(&rows[(size_t)texels->height * (size_t)stride], area->width);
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

static uint8_t *staging_in_shape(void) {
    return (uint8_t *)&shared_job.shape;
}

static void hand_over(struct text_atlas *atlas, const struct render_area *area, int32_t stride) {
    atlas->upload = (struct text_atlas_upload){*area, staging_in_shape(), stride};
    if (atlas->texels == NULL) {
        holder = atlas;
        return;
    }
    copy_tile(atlas, &atlas->upload);
    grow_dirty(atlas, area);
}

bool atlas_render_tile(struct text_atlas *atlas, const struct render_area *texels) {
    struct render_area area = tile_area(texels);
    int32_t stride = area.width * text_atlas_texel_bytes;
    if ((texels->width + tile_gutter) * (texels->height + tile_gutter) * text_atlas_texel_bytes > text_atlas_tile_bytes) {
        return false;
    }
    int32_t pad_left = gutter_before(texels->left);
    int32_t pad_top = gutter_before(texels->top);
    uint8_t *staging = staging_in_shape();
    uint8_t *origin = &staging[(size_t)pad_top * (size_t)stride + (size_t)pad_left * text_atlas_texel_bytes];
    if (!glyph_render(&shared_job, origin, stride)) {
        return false;
    }
    fill_borders(staging, stride, &area, texels);
    hand_over(atlas, &area, stride);
    return true;
}

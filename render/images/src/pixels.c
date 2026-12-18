#include "internal.h"

static int32_t clamped(int32_t value, int32_t limit) {
    return value < 0 ? 0 : (value >= limit ? limit - 1 : value);
}

static uint32_t short_side(int32_t value) {
    return value < 1 ? 1 : (value > images_side_most ? images_side_most : (uint32_t)value);
}

struct images_size images_fit(struct images_size source, struct images_size room) {
    uint32_t width = short_side(source.width);
    uint32_t height = short_side(source.height);
    uint32_t room_width = short_side(room.width);
    uint32_t room_height = short_side(room.height);
    if (width <= room_width && height <= room_height) {
        return (struct images_size){(int32_t)width, (int32_t)height};
    }
    if (width * room_height >= height * room_width) {
        uint32_t scaled = height * room_width / width;
        return (struct images_size){(int32_t)room_width, (int32_t)short_side((int32_t)scaled)};
    }
    uint32_t scaled = width * room_height / height;
    return (struct images_size){(int32_t)short_side((int32_t)scaled), (int32_t)room_height};
}

static void copy_texel(struct images_page page, int32_t across, int32_t down, const uint8_t *source) {
    if (across < 0 || down < 0 || across >= page.side || down >= page.side) {
        return;
    }
    uint8_t *target = &page.texels[((size_t)down * (size_t)page.side + (size_t)across) * images_texel_bytes];
    for (uint32_t channel = 0; channel < images_texel_bytes; channel++) {
        target[channel] = source[channel];
    }
}

static void copy_row(const struct render_area *texels, struct images_page page, struct images_pixels pixels, int32_t row) {
    int32_t source_row = clamped(row, pixels.size.height);
    for (int32_t column = -images_gutter; column < texels->width + images_gutter; column++) {
        int32_t source_column = clamped(column, pixels.size.width);
        const uint8_t *source = &pixels.bytes[(size_t)source_row * (size_t)pixels.stride + (size_t)source_column * images_texel_bytes];
        copy_texel(page, texels->left + column, texels->top + row, source);
    }
}

struct render_area images_write(const struct render_area *texels, struct images_page page, struct images_pixels pixels) {
    struct render_area none = {0, 0, 0, 0};
    bool matches = pixels.size.width == texels->width && pixels.size.height == texels->height;
    if (page.texels == NULL || pixels.bytes == NULL || !matches || pixels.stride < texels->width * images_texel_bytes) {
        return none;
    }
    for (int32_t row = -images_gutter; row < texels->height + images_gutter; row++) {
        copy_row(texels, page, pixels, row);
    }
    struct render_area footprint = {texels->left - images_gutter, texels->top - images_gutter, texels->width + images_gutter + images_gutter,
                                    texels->height + images_gutter + images_gutter};
    struct render_area whole = {0, 0, page.side, page.side};
    return render_area_meet(&footprint, &whole);
}

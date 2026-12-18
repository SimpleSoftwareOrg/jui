#ifndef JUI_RENDER_IMAGES_H
#define JUI_RENDER_IMAGES_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"

enum images_limits {
    images_capacity = 64,
    images_shelf_capacity = 32,
    images_gutter = 1,
    images_shelf_step = 16,
    images_side_most = 0xFFFF,
    images_texel_bytes = 4
};

struct images_size {
    int32_t width;
    int32_t height;
};

struct images_entry {
    struct render_area texels;
    uint32_t key;
    uint32_t shelf;
    uint32_t used;
    bool taken;
};

struct images_shelf {
    int32_t top;
    int32_t height;
    int32_t filled;
    uint32_t used;
};

struct images_pool {
    struct render_area band;
    struct images_entry entries[images_capacity];
    struct images_shelf shelves[images_shelf_capacity];
    uint32_t shelf_count;
    int32_t bottom;
    uint32_t frame;
    uint32_t evictions;
};

struct images_page {
    uint8_t *texels;
    int32_t side;
};

struct images_pixels {
    const uint8_t *bytes;
    struct images_size size;
    int32_t stride;
};

void images_reset(struct images_pool *pool, struct render_area band);
const struct render_area *images_find(struct images_pool *pool, uint32_t key);
const struct render_area *images_place(struct images_pool *pool, uint32_t key, struct images_size size);
void images_next_frame(struct images_pool *pool);
struct images_size images_fit(struct images_size source, struct images_size room);
struct render_area images_write(const struct render_area *texels, struct images_page page, struct images_pixels pixels);

#endif

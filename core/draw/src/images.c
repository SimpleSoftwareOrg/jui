#include "core/draw/draw.h"

#include <string.h>

enum {
    image_pending = 1,
    image_ready = 2,
    image_failed = 3,
    image_opaque = 255,
    half_shift = 16,
    half_mask = 65535,
    fnv_prime = 16777619u,
    byte_bits = 8,
    byte_mask = 255
};

static const uint32_t fnv_basis = 2166136261u;

void draw_images_open(JuiDrawing *drawing) {
    JuiImages *images = &drawing->images;
    struct render_area band = {0, 0, 0, 0};
    if (drawing->atlas != NULL) {
        band = text_atlas_reserve(drawing->atlas, drawing->atlas->side / jui_draw_image_band_share);
    }
    images_reset(&images->pool, band);
    memset(images->state, 0, sizeof images->state);
    images->wanted_count = 0;
    images->wanted_next = 0;
}

static uint32_t mix(uint32_t hash, uint32_t byte) {
    return (hash ^ (byte & byte_mask)) * fnv_prime;
}

static uint32_t key_of(JuiBytes url, struct images_size size) {
    uint32_t hash = fnv_basis;
    for (uint32_t i = 0; i < url.length; i++) {
        hash = mix(hash, url.bytes[i]);
    }
    uint32_t packed = (uint32_t)size.width << half_shift | ((uint32_t)size.height & half_mask);
    for (uint32_t shift = 0; shift < sizeof packed * byte_bits; shift += byte_bits) {
        hash = mix(hash, packed >> shift);
    }
    return hash;
}

static uint32_t entry_of(const struct images_pool *pool, uint32_t key) {
    for (uint32_t i = 0; i < images_capacity; i++) {
        if (pool->entries[i].taken && pool->entries[i].key == key) {
            return i;
        }
    }
    return images_capacity;
}

static uint32_t admit(JuiImages *images, uint32_t key, struct images_size size, uint32_t draw) {
    if (images_place(&images->pool, key, size) == NULL) {
        return images_capacity;
    }
    uint32_t entry = entry_of(&images->pool, key);
    if (entry < images_capacity && images->wanted_count < images_capacity) {
        images->state[entry] = image_pending;
        images->wanted[images->wanted_count] = entry;
        images->wanted_draw[images->wanted_count] = draw;
        images->wanted_count++;
    }
    return entry;
}

static uint32_t entry_for(JuiImages *images, const JuiEngine *engine, uint32_t draw, struct images_size size) {
    JuiBytes url = jui_engine_draw_text(engine, &engine->frame.draws[draw]);
    uint32_t key = key_of(url, size);
    if (url.length == 0 || size.width <= 0 || size.height <= 0) {
        return images_capacity;
    }
    if (images_find(&images->pool, key) != NULL) {
        return entry_of(&images->pool, key);
    }
    return admit(images, key, size, draw);
}

static void clip_of(JuiDrawing *drawing, const JuiFrame *frame, const JuiDraw *draw, int32_t scale) {
    if (draw->clip == 0 || draw->clip > frame->clip_count || draw->clip > jui_clip_cap) {
        render_list_clip(&drawing->list, NULL);
        return;
    }
    struct render_area area = paint_area(&frame->clips[draw->clip - 1], scale);
    render_list_clip(&drawing->list, &area);
}

static void paint_one(JuiDrawing *drawing, const JuiEngine *engine, uint32_t draw, int32_t scale) {
    JuiImages *images = &drawing->images;
    const JuiDraw *image = &engine->frame.draws[draw];
    JuiRect rect = {image->point, image->size};
    struct render_area area = paint_area(&rect, scale);
    struct images_size size = {area.width / render_subpixels, area.height / render_subpixels};
    struct images_size room = {images->pool.band.width - images_gutter - images_gutter, images->pool.band.height - images_gutter - images_gutter};
    uint32_t entry = entry_for(images, engine, draw, images_fit(size, room));
    clip_of(drawing, &engine->frame, image, scale);
    if (entry < images_capacity && images->state[entry] == image_ready) {
        struct render_image_style style = {images->pool.entries[entry].texels, {0, 0, 0, 0}, image_opaque};
        drawing->missing += render_list_image(&drawing->list, &area, &style) ? 0 : 1;
        return;
    }
    struct render_box_style style = paint_box_style(sdk_box_placeholder, scale);
    drawing->missing += render_list_box(&drawing->list, &area, &style) ? 0 : 1;
}

void draw_images_paint(JuiDrawing *drawing, const JuiEngine *engine, int32_t scale) {
    images_next_frame(&drawing->images.pool);
    for (uint32_t i = 0; i < engine->frame.draw_count && i < jui_draw_cap; i++) {
        if (engine->frame.draws[i].kind == jui_draw_image) {
            paint_one(drawing, engine, i, scale);
        }
    }
    render_list_clip(&drawing->list, NULL);
}

static uint32_t packed(int32_t first, int32_t second) {
    return (uint32_t)first | (uint32_t)second << half_shift;
}

bool jui_draw_image_request(JuiDrawing *drawing, const JuiEngine *engine, JuiImageRequest *request) {
    JuiImages *images = &drawing->images;
    if (images->wanted_next >= images->wanted_count) {
        images->wanted_count = 0;
        images->wanted_next = 0;
        return false;
    }
    const struct images_entry *entry = &images->pool.entries[images->wanted[images->wanted_next]];
    request->url = jui_engine_draw_text(engine, &engine->frame.draws[images->wanted_draw[images->wanted_next]]);
    request->origin = packed(entry->texels.left, entry->texels.top);
    request->size = packed(entry->texels.width, entry->texels.height);
    images->wanted_next++;
    return true;
}

bool jui_draw_image_ready(JuiDrawing *drawing, uint32_t origin, uint32_t size, uint32_t loaded) {
    JuiImages *images = &drawing->images;
    for (uint32_t i = 0; i < images_capacity; i++) {
        const struct images_entry *entry = &images->pool.entries[i];
        bool same = packed(entry->texels.left, entry->texels.top) == origin && packed(entry->texels.width, entry->texels.height) == size;
        if (entry->taken && same && images->state[i] == image_pending) {
            images->state[i] = loaded != 0 ? image_ready : image_failed;
            return true;
        }
    }
    return false;
}

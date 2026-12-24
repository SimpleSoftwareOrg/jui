#include <string.h>

#include "core/core.h"
#include "core/draw/draw.h"
#include "core/src/internal.h"
#include "platform/web/host/host.h"

static struct text_atlas atlas;
static _Alignas(8) uint8_t slab[jui_core_upload_bytes];
static uint32_t slab_used;
static struct text_atlas_upload held;
static bool holding;
static bool announced;

struct text_atlas *core_atlas(void) {
    return &atlas;
}

bool core_signs_send(void) {
    if (atlas.new_sign_bytes == 0 && !atlas.sign_wanted) {
        return true;
    }
    bool sent = host_sign(atlas.new_signs, atlas.new_sign_bytes);
    atlas.new_sign_bytes = 0;
    return sent;
}

uint32_t jui_web_signs_ready(void) {
    atlas.sign_rows = true;
    core_redraw();
    return (uint32_t)text_atlas_height(&atlas);
}

bool core_atlas_reset(void) {
    holding = false;
    announced = false;
    atlas.sign_source = true;
    return text_atlas_reset(&atlas, NULL, jui_core_atlas_side);
}

void core_atlas_forget(void) {
    holding = false;
    announced = false;
    text_atlas_forget(&atlas);
}

bool core_atlas_announce(void) {
    if (announced) {
        return true;
    }
    announced = host_atlas(NULL, jui_core_atlas_side, (uint32_t)text_atlas_height(&atlas));
    return announced;
}

static uint32_t tile_bytes(const struct text_atlas_upload *tile) {
    uint32_t width = tile->area.width > 0 ? (uint32_t)tile->area.width : 0;
    uint32_t height = tile->area.height > 0 ? (uint32_t)tile->area.height : 0;
    return width * height * text_atlas_texel_bytes;
}

static bool send_tile(const struct text_atlas_upload *tile) {
    uint32_t row_bytes = (uint32_t)tile->area.width * text_atlas_texel_bytes;
    uint8_t *start = slab + slab_used;
    for (int32_t row = 0; row < tile->area.height; row++) {
        memcpy(start + (size_t)row * row_bytes, tile->texels + (size_t)row * (size_t)tile->stride, row_bytes);
    }
    slab_used += tile_bytes(tile);
    uint32_t position = (uint32_t)tile->area.left | (uint32_t)tile->area.top << host_half_bits;
    uint32_t size = (uint32_t)tile->area.width | (uint32_t)tile->area.height << host_half_bits;
    return host_atlas_tile(start, position, size);
}

static bool next_tile(void) {
    for (uint32_t tries = 0; !holding && tries < jui_draw_glyphs_per_round; tries++) {
        if (text_atlas_step(&atlas, 1) == 0) {
            return false;
        }
        holding = text_atlas_take_upload(&atlas, &held);
    }
    return holding;
}

static bool upload_one(void) {
    if (!next_tile() || tile_bytes(&held) > sizeof slab - slab_used) {
        return false;
    }
    holding = !send_tile(&held);
    return !holding;
}

static uint32_t upload_round(uint32_t missing) {
    slab_used = 0;
    uint32_t sent = 0;
    while ((missing > 0 || holding) && sent < jui_draw_glyphs_per_round && upload_one()) {
        sent++;
    }
    return sent;
}

bool core_glyphs_fill(uint32_t missing) {
    if (!core_atlas_announce()) {
        return false;
    }
    uint32_t sent = upload_round(missing);
    return holding || sent > 0;
}

bool core_glyphs_step(uint32_t missing) {
    uint32_t sent = upload_round(missing);
    bool waiting = holding || (missing > 0 && sent > 0) || (atlas.sign_rows && atlas.sign_wanted);
    atlas.sign_wanted = false;
    text_atlas_next_frame(&atlas);
    return waiting;
}

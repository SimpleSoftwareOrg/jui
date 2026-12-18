#ifndef JUI_TEXT_ATLAS_H
#define JUI_TEXT_ATLAS_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"
#include "text/glyph/glyph.h"

enum text_atlas_limits {
    text_atlas_side_least = 64,
    text_atlas_side_most = 2048,
    text_atlas_texel_bytes = 4,
    text_atlas_glyph_capacity = 512,
    text_atlas_index_capacity = 1024,
    text_atlas_shelf_capacity = 64,
    text_atlas_face_capacity = 16,
    text_atlas_tile_bytes = msdf_texel_capacity * msdf_channels,
    text_atlas_em_texels = 32,
    text_atlas_range_texels = 4,
    text_atlas_plane_unit = 1024
};

enum text_atlas_state { text_atlas_free = 0, text_atlas_waiting = 1, text_atlas_ready = 2, text_atlas_blank = 3, text_atlas_failed = 4 };

struct text_atlas_glyph {
    struct render_area texels;
    int32_t plane_left;
    int32_t plane_top;
    uint32_t face;
    uint32_t glyph;
    uint32_t shelf;
    uint32_t used;
    uint32_t state;
};

struct text_atlas_shelf {
    int32_t top;
    int32_t height;
    int32_t filled;
    uint32_t used;
};

struct text_atlas {
    uint8_t *texels;
    int32_t side;
    int32_t rows;
    uint8_t tile[text_atlas_tile_bytes];
    struct glyph_job job;
    struct text_atlas_glyph glyphs[text_atlas_glyph_capacity];
    uint32_t index[text_atlas_index_capacity];
    struct text_atlas_shelf shelves[text_atlas_shelf_capacity];
    const struct font_face *faces[text_atlas_face_capacity];
    struct render_area dirty;
    uint32_t face_count;
    uint32_t shelf_count;
    uint32_t frame;
    uint32_t evictions;
};

bool text_atlas_reset(struct text_atlas *atlas, uint8_t *texels, int32_t side);
struct render_area text_atlas_reserve(struct text_atlas *atlas, int32_t rows);
uint32_t text_atlas_add_face(struct text_atlas *atlas, const struct font_face *face);
const struct text_atlas_glyph *text_atlas_lookup(struct text_atlas *atlas, uint32_t face, uint32_t glyph);
uint32_t text_atlas_step(struct text_atlas *atlas, uint32_t budget);
void text_atlas_next_frame(struct text_atlas *atlas);
bool text_atlas_take_dirty(struct text_atlas *atlas, struct render_area *area);
struct render_atlas text_atlas_view(const struct text_atlas *atlas);

#endif

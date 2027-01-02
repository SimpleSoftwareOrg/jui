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
    text_atlas_glyph_capacity = 256,
    text_atlas_index_capacity = 512,
    text_atlas_shelf_capacity = 64,
    text_atlas_face_capacity = 16,
    text_atlas_tile_bytes = 10240,
    text_atlas_tallest_thin_tile = text_atlas_tile_bytes / (2 * text_atlas_texel_bytes) - 1,
    text_atlas_staging_bytes = 3 * (text_atlas_tallest_thin_tile + 2) * text_atlas_texel_bytes,
    text_atlas_em_texels = 32,
    text_atlas_sign_texels = 48,
    text_atlas_sign_pitch = 51,
    text_atlas_sign_columns = 10,
    text_atlas_new_sign_head = 4,
    text_atlas_new_sign_capacity = 256,
    text_atlas_sign_capacity = text_atlas_sign_columns * text_atlas_sign_columns,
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

_Static_assert(text_atlas_staging_bytes <= sizeof(struct msdf_shape), "a tile is staged in the shape, which glyph_render reads before it writes");

struct text_atlas_upload {
    struct render_area area;
    const uint8_t *texels;
    int32_t stride;
};

enum text_atlas_sign_state { text_atlas_sign_none, text_atlas_sign_waiting, text_atlas_sign_ready };

struct text_atlas_words {
    const uint8_t *bytes;
    uint32_t length;
};

struct text_atlas_sign {
    uint32_t words;
    uint32_t used;
};

struct text_atlas {
    bool sign_source;
    bool sign_rows;
    bool sign_wanted;
    uint32_t new_sign_bytes;
    uint8_t new_signs[text_atlas_new_sign_capacity];
    struct text_atlas_sign signs[text_atlas_sign_capacity];
    uint8_t *texels;
    int32_t side;
    struct text_atlas_upload upload;
    struct text_atlas_glyph glyphs[text_atlas_glyph_capacity];
    uint32_t index[text_atlas_index_capacity];
    struct text_atlas_shelf shelves[text_atlas_shelf_capacity];
    const struct font_face *faces[text_atlas_face_capacity];
    struct render_area dirty;
    uint32_t face_count;
    uint32_t shelf_count;
    uint32_t frame;
    uint32_t evictions;
    uint32_t refusals;
};

__attribute__((warn_unused_result)) bool text_atlas_reset(struct text_atlas *atlas, uint8_t *texels, int32_t side);
void text_atlas_forget(struct text_atlas *atlas);
__attribute__((warn_unused_result)) uint32_t text_atlas_add_face(struct text_atlas *atlas, const struct font_face *face);
__attribute__((warn_unused_result)) const struct text_atlas_glyph *text_atlas_lookup(struct text_atlas *atlas, uint32_t face,
                                                                                     uint32_t glyph);
__attribute__((warn_unused_result)) enum text_atlas_sign_state text_atlas_sign(struct text_atlas *atlas, struct text_atlas_words words,
                                                                               struct render_area *texels);
__attribute__((warn_unused_result)) static inline int32_t text_atlas_height(const struct text_atlas *atlas) {
    return atlas->sign_rows ? atlas->side + text_atlas_sign_pitch * text_atlas_sign_columns : atlas->side;
}

__attribute__((warn_unused_result)) uint32_t text_atlas_step(struct text_atlas *atlas, uint32_t budget);

static inline void text_atlas_next_frame(struct text_atlas *atlas) {
    atlas->frame++;
}

__attribute__((warn_unused_result)) bool text_atlas_take_upload(struct text_atlas *atlas, struct text_atlas_upload *upload);
__attribute__((warn_unused_result)) bool text_atlas_take_dirty(struct text_atlas *atlas, struct render_area *area);

__attribute__((warn_unused_result)) static inline struct render_atlas text_atlas_view(const struct text_atlas *atlas) {
    struct render_atlas view = {atlas->texels, (uint32_t)atlas->side, (uint32_t)atlas->side};
    return view;
}

#endif

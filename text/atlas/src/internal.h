#ifndef JUI_TEXT_ATLAS_INTERNAL_H
#define JUI_TEXT_ATLAS_INTERNAL_H

#include "text/atlas/atlas.h"

enum atlas_internal { atlas_no_shelf = text_atlas_shelf_capacity, atlas_no_glyph = text_atlas_glyph_capacity, atlas_gutter = 1, atlas_shelf_step = 8 };

__attribute__((warn_unused_result)) uint32_t atlas_find(const struct text_atlas *atlas, uint32_t face, uint32_t glyph);
void atlas_insert(struct text_atlas *atlas, uint32_t slot);
void atlas_rebuild_index(struct text_atlas *atlas);
__attribute__((warn_unused_result)) bool atlas_evict(struct text_atlas *atlas);
void atlas_forget_signs(struct text_atlas *atlas);

static inline void atlas_open_shelves(struct text_atlas *atlas) {
    atlas->shelves[0] = (struct text_atlas_shelf){atlas_gutter, atlas->side - atlas_gutter, 0, 0};
    atlas->shelf_count = 1;
}

void atlas_empty_shelf(struct text_atlas *atlas, uint32_t index);
__attribute__((warn_unused_result)) struct glyph_job *atlas_job(void);
__attribute__((warn_unused_result)) bool atlas_tile_waits(void);
__attribute__((warn_unused_result)) bool atlas_release(const struct text_atlas *atlas);
__attribute__((warn_unused_result)) bool atlas_render_tile(struct text_atlas *atlas, const struct render_area *texels);
__attribute__((warn_unused_result)) bool atlas_place(struct text_atlas *atlas, struct text_atlas_glyph *entry, int32_t width,
                                                     int32_t height);

#endif

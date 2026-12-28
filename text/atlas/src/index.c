#include "internal.h"

static const uint32_t face_mix = 2654435761u;
static const uint32_t glyph_mix = 40503u;
static const uint32_t index_mask = text_atlas_index_capacity - 1;

static uint32_t hash_of(uint32_t face, uint32_t glyph) {
    return (face * face_mix ^ glyph * glyph_mix) & index_mask;
}

uint32_t atlas_find(const struct text_atlas *atlas, uint32_t face, uint32_t glyph) {
    uint32_t place = hash_of(face, glyph);
    for (uint32_t probe = 0; probe < text_atlas_index_capacity; probe++) {
        uint32_t stored = atlas->index[place];
        if (stored == 0) {
            return atlas_no_glyph;
        }
        const struct text_atlas_glyph *entry = &atlas->glyphs[stored - 1];
        if (entry->face == face && entry->glyph == glyph) {
            return stored - 1;
        }
        place = (place + 1) & index_mask;
    }
    return atlas_no_glyph;
}

__attribute__((noinline)) void atlas_insert(struct text_atlas *atlas, uint32_t slot) {
    const struct text_atlas_glyph *entry = &atlas->glyphs[slot];
    uint32_t place = hash_of(entry->face, entry->glyph);
    while (atlas->index[place] != 0) {
        place = (place + 1) & index_mask;
    }
    atlas->index[place] = slot + 1;
}

void atlas_rebuild_index(struct text_atlas *atlas) {
    for (uint32_t place = 0; place < text_atlas_index_capacity; place++) {
        atlas->index[place] = 0;
    }
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity; slot++) {
        if (atlas->glyphs[slot].state != text_atlas_free) {
            atlas_insert(atlas, slot);
        }
    }
}

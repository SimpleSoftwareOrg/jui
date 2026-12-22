#include "internal.h"

static const double plane_unit = text_atlas_plane_unit;
static const double em_texels = text_atlas_em_texels;
static const double range_texels = text_atlas_range_texels;

static bool side_allowed(int32_t side) {
    return side >= text_atlas_side_least && side <= text_atlas_side_most && (side & (side - 1)) == 0;
}

static void forget_glyphs(struct text_atlas *atlas) {
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity; slot++) {
        atlas->glyphs[slot] = (struct text_atlas_glyph){.state = text_atlas_free};
    }
    atlas_rebuild_index(atlas);
    atlas_open_shelves(atlas);
}

struct render_area text_atlas_reserve(struct text_atlas *atlas, int32_t rows) {
    int32_t most = atlas->side - text_atlas_side_least;
    int32_t kept = rows < 0 ? 0 : (rows > most ? most : rows);
    atlas->rows = atlas->side - kept;
    forget_glyphs(atlas);
    struct render_area band = {0, atlas->rows, atlas->side, kept};
    return band;
}

bool text_atlas_reset(struct text_atlas *atlas, uint8_t *texels, int32_t side) {
    if (!side_allowed(side)) {
        return false;
    }
    atlas->texels = texels;
    atlas->side = side;
    atlas->rows = side;
    for (size_t index = 0; texels != NULL && index < (size_t)side * (size_t)side * text_atlas_texel_bytes; index++) {
        atlas->texels[index] = 0;
    }
    forget_glyphs(atlas);
    atlas->pending = false;
    atlas->dirty = (struct render_area){0, 0, texels != NULL ? side : 0, texels != NULL ? side : 0};
    atlas->face_count = 0;
    atlas->frame = 0;
    atlas->evictions = 0;
    atlas->refusals = 0;
    return true;
}

uint32_t text_atlas_add_face(struct text_atlas *atlas, const struct font_face *face) {
    if (atlas->face_count == text_atlas_face_capacity) {
        return text_atlas_face_capacity;
    }
    atlas->faces[atlas->face_count] = face;
    atlas->face_count++;
    return atlas->face_count - 1;
}

static uint32_t free_slot(const struct text_atlas *atlas) {
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity; slot++) {
        if (atlas->glyphs[slot].state == text_atlas_free) {
            return slot;
        }
    }
    return atlas_no_glyph;
}

static uint32_t claim_slot(struct text_atlas *atlas, uint32_t face, uint32_t glyph) {
    uint32_t slot = free_slot(atlas);
    while (slot == atlas_no_glyph && atlas_evict(atlas)) {
        slot = free_slot(atlas);
    }
    if (slot == atlas_no_glyph) {
        atlas->refusals++;
        return atlas_no_glyph;
    }
    atlas->glyphs[slot] = (struct text_atlas_glyph){.face = face, .glyph = glyph, .shelf = atlas_no_shelf, .state = text_atlas_waiting};
    atlas_insert(atlas, slot);
    return slot;
}

const struct text_atlas_glyph *text_atlas_lookup(struct text_atlas *atlas, uint32_t face, uint32_t glyph) {
    if (face >= atlas->face_count) {
        return NULL;
    }
    uint32_t slot = atlas_find(atlas, face, glyph);
    slot = slot == atlas_no_glyph ? claim_slot(atlas, face, glyph) : slot;
    if (slot == atlas_no_glyph) {
        return NULL;
    }
    struct text_atlas_glyph *entry = &atlas->glyphs[slot];
    entry->used = atlas->frame;
    if (entry->state == text_atlas_ready) {
        atlas->shelves[entry->shelf].used = atlas->frame;
    }
    return entry;
}

static void store_glyph(struct text_atlas *atlas, struct text_atlas_glyph *entry) {
    const struct glyph_job *job = &atlas->job;
    entry->plane_left = msdf_whole(job->box.plane_left * plane_unit);
    entry->plane_top = msdf_whole(job->box.plane_top * plane_unit);
    entry->state = text_atlas_ready;
}

static bool make_glyph(struct text_atlas *atlas, struct text_atlas_glyph *entry) {
    struct glyph_job *job = &atlas->job;
    glyph_open(job, atlas->faces[entry->face], em_texels, range_texels);
    bool measured = glyph_measure(job, entry->glyph);
    entry->state = measured ? text_atlas_blank : text_atlas_failed;
    if (!measured || !job->box.inked) {
        return true;
    }
    entry->state = text_atlas_waiting;
    if (!atlas_place(atlas, entry, job->box.width, job->box.height)) {
        return false;
    }
    if (atlas_render_tile(atlas, &entry->texels)) {
        store_glyph(atlas, entry);
    } else {
        entry->shelf = atlas_no_shelf;
        entry->state = text_atlas_failed;
    }
    return true;
}

uint32_t text_atlas_step(struct text_atlas *atlas, uint32_t budget) {
    uint32_t made = 0;
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity && made < budget && !atlas->pending; slot++) {
        struct text_atlas_glyph *entry = &atlas->glyphs[slot];
        if (entry->state == text_atlas_waiting && make_glyph(atlas, entry)) {
            made++;
        }
    }
    return made;
}

void text_atlas_next_frame(struct text_atlas *atlas) {
    atlas->frame++;
}

bool text_atlas_take_upload(struct text_atlas *atlas, struct text_atlas_upload *upload) {
    bool pending = atlas->pending;
    *upload = atlas->upload;
    atlas->pending = false;
    return pending;
}

bool text_atlas_take_dirty(struct text_atlas *atlas, struct render_area *area) {
    *area = atlas->dirty;
    atlas->dirty = (struct render_area){0, 0, 0, 0};
    return area->width > 0 && area->height > 0;
}

struct render_atlas text_atlas_view(const struct text_atlas *atlas) {
    struct render_atlas view = {atlas->texels, (uint32_t)atlas->side, (uint32_t)atlas->side};
    return view;
}

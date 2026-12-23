#include "internal.h"

enum { shelf_waste_limit = 2 };

void atlas_open_shelves(struct text_atlas *atlas) {
    atlas->shelves[0] = (struct text_atlas_shelf){atlas_gutter, atlas->rows - atlas_gutter, 0, 0};
    atlas->shelf_count = 1;
}

static void shift_entries(struct text_atlas *atlas, uint32_t from, bool upward) {
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity; slot++) {
        struct text_atlas_glyph *entry = &atlas->glyphs[slot];
        if (entry->state == text_atlas_ready && entry->shelf >= from) {
            entry->shelf = upward ? entry->shelf + 1 : entry->shelf - 1;
        }
    }
}

static void split_shelf(struct text_atlas *atlas, uint32_t index, int32_t height) {
    struct text_atlas_shelf *shelf = &atlas->shelves[index];
    if (shelf->height - height < atlas_shelf_step || atlas->shelf_count == text_atlas_shelf_capacity) {
        return;
    }
    for (uint32_t move = atlas->shelf_count; move > index + 1; move--) {
        atlas->shelves[move] = atlas->shelves[move - 1];
    }
    atlas->shelves[index + 1] = (struct text_atlas_shelf){shelf->top + height, shelf->height - height, 0, 0};
    shelf->height = height;
    atlas->shelf_count++;
    shift_entries(atlas, index + 1, true);
}

static void merge_after(struct text_atlas *atlas, uint32_t index) {
    atlas->shelves[index].height += atlas->shelves[index + 1].height;
    for (uint32_t move = index + 1; move + 1 < atlas->shelf_count; move++) {
        atlas->shelves[move] = atlas->shelves[move + 1];
    }
    atlas->shelf_count--;
    shift_entries(atlas, index + 1, false);
}

static void merge_empty(struct text_atlas *atlas) {
    uint32_t index = 0;
    while (index + 1 < atlas->shelf_count) {
        if (atlas->shelves[index].filled == 0 && atlas->shelves[index + 1].filled == 0) {
            merge_after(atlas, index);
        } else {
            index++;
        }
    }
}

static uint32_t stalest_shelf(const struct text_atlas *atlas) {
    uint32_t found = atlas_no_shelf;
    for (uint32_t index = 0; index < atlas->shelf_count; index++) {
        const struct text_atlas_shelf *shelf = &atlas->shelves[index];
        if (shelf->filled > 0 && shelf->used != atlas->frame && (found == atlas_no_shelf || shelf->used < atlas->shelves[found].used)) {
            found = index;
        }
    }
    return found;
}

void atlas_empty_shelf(struct text_atlas *atlas, uint32_t index) {
    for (uint32_t slot = 0; slot < text_atlas_glyph_capacity; slot++) {
        struct text_atlas_glyph *entry = &atlas->glyphs[slot];
        if (entry->state == text_atlas_ready && entry->shelf == index) {
            *entry = (struct text_atlas_glyph){.state = text_atlas_free};
        }
    }
    atlas->shelves[index].filled = 0;
    atlas->evictions++;
}

static bool fits(const struct text_atlas *atlas, const struct text_atlas_shelf *shelf, int32_t width, int32_t height) {
    if (shelf->filled == 0) {
        return height <= shelf->height;
    }
    return height <= shelf->height && height * shelf_waste_limit > shelf->height && shelf->filled + width <= atlas->side;
}

static uint32_t find_shelf(struct text_atlas *atlas, int32_t width, int32_t height) {
    for (uint32_t index = 0; index < atlas->shelf_count; index++) {
        if (fits(atlas, &atlas->shelves[index], width, height)) {
            if (atlas->shelves[index].filled == 0) {
                split_shelf(atlas, index, (height + atlas_shelf_step - 1) / atlas_shelf_step * atlas_shelf_step);
            }
            return index;
        }
    }
    return atlas_no_shelf;
}

bool atlas_evict(struct text_atlas *atlas) {
    uint32_t index = stalest_shelf(atlas);
    if (index == atlas_no_shelf) {
        return false;
    }
    atlas_empty_shelf(atlas, index);
    merge_empty(atlas);
    atlas_rebuild_index(atlas);
    return true;
}

bool atlas_place(struct text_atlas *atlas, struct text_atlas_glyph *entry, int32_t width, int32_t height) {
    int32_t padded_width = width + atlas_gutter;
    int32_t padded_height = height + atlas_gutter;
    bool wide = padded_width <= atlas->side - atlas_gutter;
    uint32_t shelf = wide ? find_shelf(atlas, padded_width, padded_height) : atlas_no_shelf;
    while (shelf == atlas_no_shelf && wide && atlas_evict(atlas)) {
        shelf = find_shelf(atlas, padded_width, padded_height);
    }
    if (shelf == atlas_no_shelf) {
        atlas->refusals++;
        return false;
    }
    struct text_atlas_shelf *chosen = &atlas->shelves[shelf];
    int32_t left = chosen->filled == 0 ? atlas_gutter : chosen->filled;
    entry->texels = (struct render_area){left, chosen->top, width, height};
    entry->shelf = shelf;
    chosen->filled = left + padded_width;
    chosen->used = atlas->frame;
    return true;
}

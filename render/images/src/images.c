#include "internal.h"

void images_reset(struct images_pool *pool, struct render_area band) {
    pool->band = band;
    for (uint32_t index = 0; index < images_capacity; index++) {
        pool->entries[index] = (struct images_entry){{0, 0, 0, 0}, 0, 0, 0, false};
    }
    pool->shelf_count = 0;
    pool->bottom = 0;
    pool->frame = 1;
    pool->evictions = 0;
}

static uint32_t entry_of(const struct images_pool *pool, uint32_t key) {
    for (uint32_t index = 0; index < images_capacity; index++) {
        if (pool->entries[index].taken && pool->entries[index].key == key) {
            return index;
        }
    }
    return images_none;
}

static const struct render_area *touch(struct images_pool *pool, uint32_t index) {
    struct images_entry *entry = &pool->entries[index];
    entry->used = pool->frame;
    pool->shelves[entry->shelf].used = pool->frame;
    return &entry->texels;
}

const struct render_area *images_find(struct images_pool *pool, uint32_t key) {
    uint32_t index = entry_of(pool, key);
    return index == images_none ? NULL : touch(pool, index);
}

static uint32_t shelf_for(struct images_pool *pool, struct images_size slot) {
    uint32_t shelf = images_fitting_shelf(pool, slot);
    if (shelf == images_no_shelf) {
        shelf = images_new_shelf(pool, slot);
    }
    if (shelf == images_no_shelf && images_trim(pool)) {
        shelf = images_new_shelf(pool, slot);
    }
    return shelf == images_no_shelf ? images_evict_shelf(pool, slot) : shelf;
}

static bool usable_size(struct images_size size) {
    return size.width > 0 && size.height > 0 && size.width <= images_side_most && size.height <= images_side_most;
}

const struct render_area *images_place(struct images_pool *pool, uint32_t key, struct images_size size) {
    uint32_t known = entry_of(pool, key);
    if (known != images_none || !usable_size(size)) {
        return known == images_none ? NULL : touch(pool, known);
    }
    if (images_free_entry(pool) == images_none) {
        images_evict_any(pool);
    }
    uint32_t index = images_free_entry(pool);
    struct images_size slot = {size.width + images_gutter + images_gutter, size.height + images_gutter + images_gutter};
    uint32_t shelf = index == images_none ? images_no_shelf : shelf_for(pool, slot);
    if (shelf == images_no_shelf) {
        return NULL;
    }
    struct images_shelf *row = &pool->shelves[shelf];
    struct render_area texels = {pool->band.left + row->filled + images_gutter, pool->band.top + row->top + images_gutter, size.width, size.height};
    row->filled += slot.width;
    pool->entries[index] = (struct images_entry){texels, key, shelf, pool->frame, true};
    return touch(pool, index);
}

void images_next_frame(struct images_pool *pool) {
    pool->frame++;
}

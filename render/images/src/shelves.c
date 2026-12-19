#include "internal.h"

uint32_t images_free_entry(const struct images_pool *pool) {
    for (uint32_t index = 0; index < images_capacity; index++) {
        if (!pool->entries[index].taken) {
            return index;
        }
    }
    return images_none;
}

static bool shelf_fits(const struct images_pool *pool, const struct images_shelf *shelf, struct images_size slot) {
    return slot.height <= shelf->height && slot.height * images_waste_limit > shelf->height && shelf->filled + slot.width <= pool->band.width;
}

uint32_t images_fitting_shelf(const struct images_pool *pool, struct images_size slot) {
    for (uint32_t index = 0; index < pool->shelf_count; index++) {
        if (shelf_fits(pool, &pool->shelves[index], slot)) {
            return index;
        }
    }
    return images_no_shelf;
}

uint32_t images_new_shelf(struct images_pool *pool, struct images_size slot) {
    int32_t height = (slot.height + images_shelf_step - 1) / images_shelf_step * images_shelf_step;
    if (pool->shelf_count == images_shelf_capacity || pool->bottom + height > pool->band.height || slot.width > pool->band.width) {
        return images_no_shelf;
    }
    pool->shelves[pool->shelf_count] = (struct images_shelf){pool->bottom, height, 0, pool->frame};
    pool->bottom += height;
    pool->shelf_count++;
    return pool->shelf_count - 1;
}

static void empty_shelf(struct images_pool *pool, uint32_t shelf) {
    for (uint32_t index = 0; index < images_capacity; index++) {
        if (pool->entries[index].taken && pool->entries[index].shelf == shelf) {
            pool->entries[index].taken = false;
        }
    }
    pool->shelves[shelf].filled = 0;
    pool->evictions++;
}

static uint32_t stalest(const struct images_pool *pool, struct images_size slot) {
    uint32_t found = images_no_shelf;
    for (uint32_t index = 0; index < pool->shelf_count; index++) {
        const struct images_shelf *shelf = &pool->shelves[index];
        bool tall = slot.height <= shelf->height && slot.width <= pool->band.width;
        if (tall && shelf->used < pool->frame && (found == images_no_shelf || shelf->used < pool->shelves[found].used)) {
            found = index;
        }
    }
    return found;
}

bool images_trim(struct images_pool *pool) {
    bool trimmed = false;
    while (pool->shelf_count > 0 && pool->shelves[pool->shelf_count - 1].used < pool->frame) {
        uint32_t last = pool->shelf_count - 1;
        empty_shelf(pool, last);
        pool->bottom -= pool->shelves[last].height;
        pool->shelf_count = last;
        trimmed = true;
    }
    return trimmed;
}

uint32_t images_evict_shelf(struct images_pool *pool, struct images_size slot) {
    uint32_t shelf = stalest(pool, slot);
    if (shelf != images_no_shelf) {
        empty_shelf(pool, shelf);
    }
    return shelf;
}

void images_evict_any(struct images_pool *pool) {
    struct images_size smallest = {0, 0};
    uint32_t shelf = stalest(pool, smallest);
    if (shelf != images_no_shelf) {
        empty_shelf(pool, shelf);
    }
}

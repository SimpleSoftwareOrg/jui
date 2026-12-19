#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

#include "internal.h"
#include "platform/native/driver/driver.h"

typedef bool (*vulkan_start_call)(uint32_t width, uint32_t height, uint32_t capacity, const struct render_atlas *atlas);
typedef bool (*vulkan_atlas_call)(const struct render_atlas *atlas, const struct render_area *dirty);
typedef bool (*vulkan_tile_call)(const uint8_t *texels, int32_t stride, const struct render_area *area);
typedef bool (*vulkan_draw_call)(const struct render_list *list);
typedef bool (*vulkan_part_call)(const struct render_list *list);
typedef const uint8_t *(*vulkan_pixels_call)(void);
typedef uint32_t (*vulkan_count_call)(void);
typedef void (*vulkan_stop_call)(void);

struct vulkan_table {
    vulkan_start_call start;
    vulkan_atlas_call atlas;
    vulkan_tile_call tile;
    vulkan_draw_call draw;
    vulkan_part_call part;
    vulkan_pixels_call pixels;
    vulkan_count_call messages;
    vulkan_stop_call stop;
};

struct vulkan_slot {
    void *library;
    struct vulkan_table table;
    bool tried;
    bool loaded;
    bool running;
};

static struct vulkan_slot slot;

static bool find(const char *name, void *target, size_t size) {
    void *symbol = dlsym(slot.library, name);
    if (symbol == NULL) {
        android_note(name, 0, 0);
        return false;
    }
    memcpy(target, &symbol, size);
    return true;
}

static bool load(void) {
    if (slot.tried) {
        return slot.loaded;
    }
    slot.tried = true;
    slot.library = dlopen("libjuivk.so", RTLD_NOW | RTLD_LOCAL);
    if (slot.library == NULL) {
        android_note("no libjuivk.so: the cpu rasteriser draws", 0, 0);
        return false;
    }
    struct vulkan_table *table = &slot.table;
    slot.loaded = find("juivk_start", &table->start, sizeof table->start) && find("juivk_atlas", &table->atlas, sizeof table->atlas) &&
                  find("juivk_tile", &table->tile, sizeof table->tile) &&
                  find("juivk_draw", &table->draw, sizeof table->draw) && find("juivk_part", &table->part, sizeof table->part) &&
                  find("juivk_pixels", &table->pixels, sizeof table->pixels) &&
                  find("juivk_messages", &table->messages, sizeof table->messages) && find("juivk_stop", &table->stop, sizeof table->stop);
    return slot.loaded;
}

bool android_vulkan_start(uint32_t width, uint32_t height, const struct render_atlas *atlas) {
    if (!load()) {
        return false;
    }
    slot.running = slot.table.start(width, height, driver_frame_capacity, atlas);
    return slot.running;
}

bool android_vulkan_atlas(const struct render_atlas *atlas, const struct render_area *dirty) {
    return slot.running && slot.table.atlas(atlas, dirty);
}

bool android_vulkan_tile(const struct text_atlas_upload *tile) {
    return slot.running && slot.table.tile(tile->texels, tile->stride, &tile->area);
}

bool android_vulkan_part(const struct render_list *list) {
    return slot.running && slot.table.part(list);
}

bool android_vulkan_draw(const struct render_list *list) {
    return slot.running && slot.table.draw(list);
}

const uint8_t *android_vulkan_pixels(void) {
    return slot.running ? slot.table.pixels() : NULL;
}

void android_vulkan_stop(void) {
    if (slot.running) {
        android_note("vulkan stopped, validation messages", slot.table.messages(), 0);
        slot.table.stop();
        slot.running = false;
    }
}

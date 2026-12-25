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

enum { vulkan_symbol_count = 8 };

_Static_assert(sizeof(struct vulkan_table) == vulkan_symbol_count * sizeof(void *), "vulkan_table holds function pointers");

static struct vulkan_slot slot;

static bool load(void) {
    static const char names[] = "juivk_start\0juivk_atlas\0juivk_tile\0juivk_draw\0juivk_part\0juivk_pixels\0juivk_messages\0juivk_stop\0";
    if (slot.tried) {
        return slot.loaded;
    }
    slot.tried = true;
    slot.library = dlopen("libjuivk.so", RTLD_NOW | RTLD_LOCAL);
    if (slot.library == NULL) {
        android_note("no libjuivk.so: the cpu rasteriser draws", 0, 0);
        return false;
    }
    const char *missing = android_load_symbols(slot.library, names, &slot.table, vulkan_symbol_count);
    if (missing != NULL) {
        android_note(missing, 0, 0);
    }
    slot.loaded = missing == NULL;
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

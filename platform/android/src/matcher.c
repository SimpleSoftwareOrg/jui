#include <dlfcn.h>
#include <stddef.h>
#include <string.h>

#include "internal.h"

enum matcher_constants {
    matcher_weight_normal = 400,
    matcher_plane_size = 0x10000,
    matcher_high_first = 0xD800,
    matcher_low_first = 0xDC00,
    matcher_half_bits = 10,
    matcher_half_mask = 0x3FF,
    matcher_units = 2
};

struct AFontMatcher;
struct AFont;

typedef struct AFontMatcher *(*matcher_create_call)(void);
typedef void (*matcher_style_call)(struct AFontMatcher *matcher, uint16_t weight, bool italic);
typedef struct AFont *(*matcher_match_call)(const struct AFontMatcher *matcher, const char *family, const uint16_t *text, uint32_t length,
                                            uint32_t *run);
typedef void (*matcher_destroy_call)(struct AFontMatcher *matcher);
typedef const char *(*font_path_call)(const struct AFont *font);
typedef size_t (*font_index_call)(const struct AFont *font);
typedef void (*font_close_call)(struct AFont *font);

struct matcher_table {
    matcher_create_call create;
    matcher_style_call style;
    matcher_match_call match;
    matcher_destroy_call destroy;
    font_path_call path;
    font_index_call index;
    font_close_call close;
};

struct matcher_slot {
    void *library;
    struct matcher_table table;
    bool tried;
    bool loaded;
};

static struct matcher_slot slot;

static bool find(const char *name, void *target, size_t size) {
    void *symbol = dlsym(slot.library, name);
    if (symbol == NULL) {
        return false;
    }
    memcpy(target, &symbol, size);
    return true;
}

static bool load_table(void) {
    struct matcher_table *table = &slot.table;
    return find("AFontMatcher_create", &table->create, sizeof table->create) &&
           find("AFontMatcher_setStyle", &table->style, sizeof table->style) &&
           find("AFontMatcher_match", &table->match, sizeof table->match) &&
           find("AFontMatcher_destroy", &table->destroy, sizeof table->destroy) &&
           find("AFont_getFontFilePath", &table->path, sizeof table->path) &&
           find("AFont_getCollectionIndex", &table->index, sizeof table->index) && find("AFont_close", &table->close, sizeof table->close);
}

static bool load(void) {
    if (slot.tried) {
        return slot.loaded;
    }
    slot.tried = true;
    slot.library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    slot.loaded = slot.library != NULL && load_table();
    if (!slot.loaded) {
        android_note("font matcher unavailable", 0, 0);
    }
    return slot.loaded;
}

static uint32_t utf16_of(uint32_t codepoint, uint16_t *units) {
    if (codepoint < matcher_plane_size) {
        units[0] = (uint16_t)codepoint;
        return 1;
    }
    uint32_t offset = codepoint - matcher_plane_size;
    units[0] = (uint16_t)(matcher_high_first + (offset >> matcher_half_bits));
    units[1] = (uint16_t)(matcher_low_first + (offset & matcher_half_mask));
    return matcher_units;
}

static bool copy_path(struct AFont *font, char *path, uint32_t size) {
    const char *found = slot.table.path(font);
    size_t length = found == NULL ? 0 : strlen(found);
    if (length == 0 || length >= size) {
        return false;
    }
    if (slot.table.index(font) != 0) {
        android_note_text("font fallback in a collection, skipped", (const uint8_t *)found, (uint32_t)length, (int64_t)slot.table.index(font));
        return false;
    }
    memcpy(path, found, length + 1);
    return true;
}

bool android_match(uint32_t codepoint, char *path, uint32_t size) {
    if (!load()) {
        return false;
    }
    struct AFontMatcher *matcher = slot.table.create();
    if (matcher == NULL) {
        return false;
    }
    uint16_t units[matcher_units];
    uint32_t count = utf16_of(codepoint, units);
    uint32_t run = 0;
    slot.table.style(matcher, matcher_weight_normal, false);
    struct AFont *font = slot.table.match(matcher, "sans-serif", units, count, &run);
    bool copied = font != NULL && copy_path(font, path, size);
    if (font != NULL) {
        slot.table.close(font);
    }
    slot.table.destroy(matcher);
    return copied;
}

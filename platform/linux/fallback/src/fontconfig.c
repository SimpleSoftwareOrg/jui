#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#include "platform/linux/fallback/fallback.h"

enum { fontconfig_match_pattern = 0, fontconfig_result_match = 0 };

typedef void *(*config_call)(void);
typedef void *(*create_call)(void);
typedef int (*add_char_call)(void *set, uint32_t codepoint);
typedef int (*add_set_call)(void *pattern, const char *object, const void *set);
typedef int (*substitute_call)(void *config, void *pattern, int kind);
typedef void (*default_call)(void *pattern);
typedef void *(*match_call)(void *config, void *pattern, int *result);
typedef int (*string_call)(const void *pattern, const char *object, int number, char **text);
typedef int (*integer_call)(const void *pattern, const char *object, int number, int *value);
typedef int (*get_set_call)(const void *pattern, const char *object, int number, void **set);
typedef int (*has_char_call)(const void *set, uint32_t codepoint);
typedef void (*destroy_call)(void *thing);

struct fontconfig_table {
    config_call config;
    create_call pattern;
    create_call set;
    add_char_call add_char;
    add_set_call add_set;
    substitute_call substitute;
    default_call defaults;
    match_call match;
    string_call string;
    integer_call integer;
    get_set_call get_set;
    has_char_call has_char;
    destroy_call pattern_destroy;
    destroy_call set_destroy;
};

struct fontconfig_slot {
    void *library;
    void *config;
    struct fontconfig_table table;
    bool tried;
    bool loaded;
};

static struct fontconfig_slot slot;

static bool find(const char *name, void *target, size_t size) {
    void *symbol = dlsym(slot.library, name);
    if (symbol != NULL) {
        memcpy(target, &symbol, size);
    }
    return symbol != NULL;
}

static bool find_matching(struct fontconfig_table *table) {
    return find("FcPatternCreate", &table->pattern, sizeof table->pattern) && find("FcCharSetCreate", &table->set, sizeof table->set) &&
           find("FcCharSetAddChar", &table->add_char, sizeof table->add_char) &&
           find("FcPatternAddCharSet", &table->add_set, sizeof table->add_set) &&
           find("FcConfigSubstitute", &table->substitute, sizeof table->substitute) &&
           find("FcDefaultSubstitute", &table->defaults, sizeof table->defaults) && find("FcFontMatch", &table->match, sizeof table->match);
}

static bool find_reading(struct fontconfig_table *table) {
    return find("FcPatternGetString", &table->string, sizeof table->string) &&
           find("FcPatternGetInteger", &table->integer, sizeof table->integer) &&
           find("FcPatternGetCharSet", &table->get_set, sizeof table->get_set) &&
           find("FcCharSetHasChar", &table->has_char, sizeof table->has_char) &&
           find("FcPatternDestroy", &table->pattern_destroy, sizeof table->pattern_destroy) &&
           find("FcCharSetDestroy", &table->set_destroy, sizeof table->set_destroy);
}

static bool load(void) {
    if (slot.tried) {
        return slot.loaded;
    }
    slot.tried = true;
    slot.library = dlopen("libfontconfig.so.1", RTLD_NOW | RTLD_LOCAL);
    struct fontconfig_table *table = &slot.table;
    bool found = slot.library != NULL && find("FcInitLoadConfigAndFonts", &table->config, sizeof table->config) && find_matching(table) &&
                 find_reading(table);
    slot.config = found ? table->config() : NULL;
    slot.loaded = slot.config != NULL;
    return slot.loaded;
}

static void *query(uint32_t codepoint) {
    struct fontconfig_table *table = &slot.table;
    void *pattern = table->pattern();
    void *set = table->set();
    bool built = pattern != NULL && set != NULL && table->add_char(set, codepoint) != 0 && table->add_set(pattern, "charset", set) != 0;
    if (set != NULL) {
        table->set_destroy(set);
    }
    built = built && table->substitute(slot.config, pattern, fontconfig_match_pattern) != 0;
    if (built) {
        table->defaults(pattern);
    }
    int result = -1;
    void *matched = built ? table->match(slot.config, pattern, &result) : NULL;
    if (pattern != NULL) {
        table->pattern_destroy(pattern);
    }
    if (matched != NULL && result != fontconfig_result_match) {
        table->pattern_destroy(matched);
        matched = NULL;
    }
    return matched;
}

static bool read_match(const void *matched, uint32_t codepoint, FallbackMatch *match) {
    struct fontconfig_table *table = &slot.table;
    void *set = NULL;
    char *file = NULL;
    int index = 0;
    bool covers = table->get_set(matched, "charset", 0, &set) == fontconfig_result_match && table->has_char(set, codepoint) != 0;
    bool named = covers && table->string(matched, "file", 0, &file) == fontconfig_result_match && file != NULL;
    if (named && table->integer(matched, "index", 0, &index) != fontconfig_result_match) {
        index = 0;
    }
    int written = named ? snprintf(match->path, sizeof match->path, "%s", file) : -1;
    match->index = index;
    return written > 0 && written < (int)sizeof match->path;
}

bool fallback_lookup(uint32_t codepoint, FallbackMatch *match) {
    void *matched = load() ? query(codepoint) : NULL;
    if (matched == NULL) {
        return false;
    }
    bool found = read_match(matched, codepoint, match);
    slot.table.pattern_destroy(matched);
    return found;
}

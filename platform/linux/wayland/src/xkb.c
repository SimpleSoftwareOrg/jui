#include "platform/linux/wayland/src/xkb.h"

#include <string.h>

struct xkb_slot {
    const char *name;
    void *place;
};

void (*xkb_compose_state_unref)(struct xkb_compose_state *state);
void (*xkb_compose_table_unref)(struct xkb_compose_table *table);
void (*xkb_state_unref)(struct xkb_state *state);
void (*xkb_keymap_unref)(struct xkb_keymap *keymap);
void (*xkb_context_unref)(struct xkb_context *context);
struct xkb_compose_table *(*xkb_compose_table_new_from_locale)(struct xkb_context *context, const char *locale,
        enum xkb_compose_compile_flags flags);
struct xkb_compose_state *(*xkb_compose_state_new)(struct xkb_compose_table *table, enum xkb_compose_state_flags flags);
struct xkb_context *(*xkb_context_new)(enum xkb_context_flags flags);
struct xkb_keymap *(*xkb_keymap_new_from_buffer)(struct xkb_context *context, const char *buffer, size_t length,
        enum xkb_keymap_format format, enum xkb_keymap_compile_flags flags);
struct xkb_state *(*xkb_state_new)(struct xkb_keymap *keymap);
int (*xkb_state_mod_name_is_active)(struct xkb_state *state, const char *name, enum xkb_state_component type);
enum xkb_state_component (*xkb_state_update_mask)(struct xkb_state *state, xkb_mod_mask_t depressed, xkb_mod_mask_t latched,
        xkb_mod_mask_t locked, xkb_layout_index_t depressed_layout, xkb_layout_index_t latched_layout,
        xkb_layout_index_t locked_layout);
enum xkb_compose_feed_result (*xkb_compose_state_feed)(struct xkb_compose_state *state, xkb_keysym_t keysym);
enum xkb_compose_status (*xkb_compose_state_get_status)(struct xkb_compose_state *state);
xkb_keysym_t (*xkb_compose_state_get_one_sym)(struct xkb_compose_state *state);
int (*xkb_compose_state_get_utf8)(struct xkb_compose_state *state, char *buffer, size_t size);
void (*xkb_compose_state_reset)(struct xkb_compose_state *state);
xkb_keysym_t (*xkb_state_key_get_one_sym)(struct xkb_state *state, xkb_keycode_t key);
int (*xkb_state_key_get_utf8)(struct xkb_state *state, xkb_keycode_t key, char *buffer, size_t size);
int (*xkb_keymap_key_repeats)(struct xkb_keymap *keymap, xkb_keycode_t key);

static const struct xkb_slot slots[xkb_function_count] = {
    {"xkb_compose_state_unref", &xkb_compose_state_unref},
    {"xkb_compose_table_unref", &xkb_compose_table_unref},
    {"xkb_state_unref", &xkb_state_unref},
    {"xkb_keymap_unref", &xkb_keymap_unref},
    {"xkb_context_unref", &xkb_context_unref},
    {"xkb_compose_table_new_from_locale", &xkb_compose_table_new_from_locale},
    {"xkb_compose_state_new", &xkb_compose_state_new},
    {"xkb_context_new", &xkb_context_new},
    {"xkb_keymap_new_from_buffer", &xkb_keymap_new_from_buffer},
    {"xkb_state_new", &xkb_state_new},
    {"xkb_state_mod_name_is_active", &xkb_state_mod_name_is_active},
    {"xkb_state_update_mask", &xkb_state_update_mask},
    {"xkb_compose_state_feed", &xkb_compose_state_feed},
    {"xkb_compose_state_get_status", &xkb_compose_state_get_status},
    {"xkb_compose_state_get_one_sym", &xkb_compose_state_get_one_sym},
    {"xkb_compose_state_get_utf8", &xkb_compose_state_get_utf8},
    {"xkb_compose_state_reset", &xkb_compose_state_reset},
    {"xkb_state_key_get_one_sym", &xkb_state_key_get_one_sym},
    {"xkb_state_key_get_utf8", &xkb_state_key_get_utf8},
    {"xkb_keymap_key_repeats", &xkb_keymap_key_repeats},
};

static void store(uint32_t index, xkb_any_function entry) {
    memcpy(slots[index].place, &entry, sizeof entry);
}

bool xkb_fill(xkb_lookup lookup) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < xkb_function_count; index++) {
        xkb_any_function entry = lookup(slots[index].name);
        found += entry != NULL ? 1u : 0u;
        store(index, entry);
    }
    for (uint32_t index = 0; found < xkb_function_count && index < xkb_function_count; index++) {
        store(index, NULL);
    }
    return found == xkb_function_count;
}

bool xkb_loaded(void) {
    return xkb_context_new != NULL;
}

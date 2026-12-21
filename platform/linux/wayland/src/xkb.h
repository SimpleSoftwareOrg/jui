#ifndef JUI_PLATFORM_LINUX_WAYLAND_XKB_H
#define JUI_PLATFORM_LINUX_WAYLAND_XKB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t xkb_keysym_t;
typedef uint32_t xkb_keycode_t;
typedef uint32_t xkb_mod_mask_t;
typedef uint32_t xkb_layout_index_t;

struct xkb_context;
struct xkb_keymap;
struct xkb_state;
struct xkb_compose_table;
struct xkb_compose_state;

enum xkb_context_flags { XKB_CONTEXT_NO_FLAGS = 0 };
enum xkb_keymap_format { XKB_KEYMAP_FORMAT_TEXT_V1 = 1 };
enum xkb_keymap_compile_flags { XKB_KEYMAP_COMPILE_NO_FLAGS = 0 };
enum xkb_state_component { XKB_STATE_MODS_EFFECTIVE = 8 };
enum xkb_compose_compile_flags { XKB_COMPOSE_COMPILE_NO_FLAGS = 0 };
enum xkb_compose_state_flags { XKB_COMPOSE_STATE_NO_FLAGS = 0 };
enum xkb_compose_status { XKB_COMPOSE_NOTHING = 0, XKB_COMPOSE_COMPOSING = 1, XKB_COMPOSE_COMPOSED = 2, XKB_COMPOSE_CANCELLED = 3 };
enum xkb_compose_feed_result { XKB_COMPOSE_FEED_IGNORED = 0, XKB_COMPOSE_FEED_ACCEPTED = 1 };
enum xkb_key_names { XKB_KEY_NoSymbol = 0 };
enum xkb_table_size { xkb_function_count = 20 };

typedef void (*xkb_any_function)(void);
typedef xkb_any_function (*xkb_lookup)(const char *name);

extern void (*xkb_compose_state_unref)(struct xkb_compose_state *state);
extern void (*xkb_compose_table_unref)(struct xkb_compose_table *table);
extern void (*xkb_state_unref)(struct xkb_state *state);
extern void (*xkb_keymap_unref)(struct xkb_keymap *keymap);
extern void (*xkb_context_unref)(struct xkb_context *context);
extern struct xkb_compose_table *(*xkb_compose_table_new_from_locale)(struct xkb_context *context, const char *locale,
        enum xkb_compose_compile_flags flags);
extern struct xkb_compose_state *(*xkb_compose_state_new)(struct xkb_compose_table *table, enum xkb_compose_state_flags flags);
extern struct xkb_context *(*xkb_context_new)(enum xkb_context_flags flags);
extern struct xkb_keymap *(*xkb_keymap_new_from_buffer)(struct xkb_context *context, const char *buffer, size_t length,
        enum xkb_keymap_format format, enum xkb_keymap_compile_flags flags);
extern struct xkb_state *(*xkb_state_new)(struct xkb_keymap *keymap);
extern int (*xkb_state_mod_name_is_active)(struct xkb_state *state, const char *name, enum xkb_state_component type);
extern enum xkb_state_component (*xkb_state_update_mask)(struct xkb_state *state, xkb_mod_mask_t depressed, xkb_mod_mask_t latched,
        xkb_mod_mask_t locked, xkb_layout_index_t depressed_layout, xkb_layout_index_t latched_layout,
        xkb_layout_index_t locked_layout);
extern enum xkb_compose_feed_result (*xkb_compose_state_feed)(struct xkb_compose_state *state, xkb_keysym_t keysym);
extern enum xkb_compose_status (*xkb_compose_state_get_status)(struct xkb_compose_state *state);
extern xkb_keysym_t (*xkb_compose_state_get_one_sym)(struct xkb_compose_state *state);
extern int (*xkb_compose_state_get_utf8)(struct xkb_compose_state *state, char *buffer, size_t size);
extern void (*xkb_compose_state_reset)(struct xkb_compose_state *state);
extern xkb_keysym_t (*xkb_state_key_get_one_sym)(struct xkb_state *state, xkb_keycode_t key);
extern int (*xkb_state_key_get_utf8)(struct xkb_state *state, xkb_keycode_t key, char *buffer, size_t size);
extern int (*xkb_keymap_key_repeats)(struct xkb_keymap *keymap, xkb_keycode_t key);

bool xkb_fill(xkb_lookup lookup);
bool xkb_loaded(void);

#endif

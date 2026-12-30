#ifndef JUI_PLATFORM_LINUX_WAYLAND_INTERNAL_H
#define JUI_PLATFORM_LINUX_WAYLAND_INTERNAL_H

#include <stddef.h>

#include "platform/linux/wayland/src/opcodes.h"
#include "platform/linux/wayland/src/wire.h"
#include "platform/linux/wayland/src/xkb.h"
#include "platform/linux/wayland/wayland.h"

enum window_limits { object_capacity = 256, buffer_count = 2, display_id = 1, scale_unit = 120, fixed_unit = 256, subpixel_unit = 64 };

enum object_kind {
    kind_free = 0,
    kind_display,
    kind_registry,
    kind_sync,
    kind_frame,
    kind_compositor,
    kind_shm,
    kind_pool,
    kind_buffer,
    kind_surface,
    kind_wm_base,
    kind_xdg_surface,
    kind_toplevel,
    kind_seat,
    kind_pointer,
    kind_keyboard,
    kind_viewporter,
    kind_viewport,
    kind_fraction_manager,
    kind_fraction,
    kind_text_manager,
    kind_text_input,
    kind_cursor_manager,
    kind_cursor_device,
    kind_data_manager,
    kind_data_device,
    kind_data_source,
    kind_dead
};

struct window_buffer {
    uint32_t handle;
    uint8_t *pixels;
    int32_t width;
    int32_t height;
    bool busy;
};

struct window_keys {
    struct xkb_context *context;
    struct xkb_keymap *keymap;
    struct xkb_state *state;
    struct xkb_compose_table *table;
    struct xkb_compose_state *compose;
    uint32_t modifiers;
    uint32_t repeat_key;
    uint32_t repeat_rate;
    uint32_t repeat_delay;
    int64_t repeat_at;
};

struct window_text {
    char commit[wayland_text_bytes];
    uint32_t commit_length;
    char preedit[wayland_text_bytes];
    uint32_t preedit_length;
    int32_t caret;
    uint32_t commits;
    bool enabled;
    bool secret;
    bool composing;
    bool taken_composing;
    bool preedit_changed;
};

struct window_clipboard {
    uint32_t incoming;
    uint32_t offer;
    bool incoming_text;
    bool offer_text;
    bool copying;
    int reading;
    uint32_t copied_length;
    uint32_t pasted_length;
    uint8_t copied[wayland_clip_bytes];
    uint8_t pasted[wayland_clip_bytes];
};

struct window_ids {
    uint32_t registry;
    uint32_t compositor;
    uint32_t shm;
    uint32_t wm_base;
    uint32_t seat;
    uint32_t surface;
    uint32_t xdg_surface;
    uint32_t toplevel;
    uint32_t pointer;
    uint32_t keyboard;
    uint32_t viewporter;
    uint32_t viewport;
    uint32_t fraction_manager;
    uint32_t fraction;
    uint32_t text_manager;
    uint32_t text_input;
    uint32_t cursor_manager;
    uint32_t cursor_device;
    uint32_t data_manager;
    uint32_t data_device;
    uint32_t data_source;
    uint32_t pool;
    uint32_t sync;
    uint32_t frame;
};

struct wayland_window {
    struct wire wire;
    uint8_t kinds[object_capacity];
    struct window_ids ids;
    uint32_t seat_version;
    uint32_t compositor_version;
    struct window_buffer buffers[buffer_count];
    uint32_t drawn;
    int pool_file;
    uint8_t *pool_memory;
    size_t pool_bytes;
    int32_t width;
    int32_t height;
    int32_t next_width;
    int32_t next_height;
    uint32_t configure_serial;
    uint32_t scale;
    uint32_t integer_scale;
    bool configured;
    bool closed;
    bool maximized;
    bool frame_pending;
    bool synced;
    int32_t pointer_across;
    int32_t pointer_down;
    uint32_t pointer_serial;
    uint32_t input_serial;
    struct window_keys keys;
    struct window_text text;
    struct window_clipboard clipboard;
    struct wayland_input queue[wayland_input_capacity];
    uint32_t queue_first;
    uint32_t queue_count;
};

uint32_t window_new_id(struct wayland_window *window, uint32_t kind);
void window_push(struct wayland_window *window, const struct wayland_input *input);
int64_t window_now_ms(void);
void registry_bind_all(struct wayland_window *window, struct wire_message *message);
void registry_global(struct wayland_window *window, struct wire_message *message);
bool buffers_prepare(struct wayland_window *window);
void buffers_release(struct wayland_window *window, uint32_t handle);
void surface_setup(struct wayland_window *window, const char *title);
void surface_event(struct wayland_window *window, uint32_t kind, struct wire_message *message);
void seat_setup(struct wayland_window *window);
void seat_event(struct wayland_window *window, uint32_t kind, struct wire_message *message);
void pointer_event(struct wayland_window *window, struct wire_message *message);
void keyboard_event(struct wayland_window *window, struct wire_message *message);
void keyboard_repeat(struct wayland_window *window);
void keyboard_release(struct window_keys *keys);
void text_input_event(struct wayland_window *window, struct wire_message *message);
void clipboard_setup(struct wayland_window *window);
bool clipboard_event(struct wayland_window *window, uint32_t kind, struct wire_message *message);
void clipboard_read(struct wayland_window *window);

#endif

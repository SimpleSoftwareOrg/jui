#include <string.h>

#include "platform/linux/wayland/src/internal.h"

enum { seat_version_used = 9, compositor_version_used = 6, wm_base_version_used = 5, data_manager_version_used = 3 };

struct known_global {
    const char *name;
    uint32_t kind;
    uint32_t version;
    size_t field;
};

static const struct known_global known[] = {
    {"wl_compositor", kind_compositor, compositor_version_used, offsetof(struct window_ids, compositor)},
    {"wl_shm", kind_shm, wl_shm_version, offsetof(struct window_ids, shm)},
    {"xdg_wm_base", kind_wm_base, wm_base_version_used, offsetof(struct window_ids, wm_base)},
    {"wl_seat", kind_seat, seat_version_used, offsetof(struct window_ids, seat)},
    {"wp_viewporter", kind_viewporter, wp_viewporter_version, offsetof(struct window_ids, viewporter)},
    {"wp_fractional_scale_manager_v1", kind_fraction_manager, wp_fractional_scale_manager_v1_version, offsetof(struct window_ids, fraction_manager)},
    {"zwp_text_input_manager_v3", kind_text_manager, zwp_text_input_manager_v3_version, offsetof(struct window_ids, text_manager)},
    {"wp_cursor_shape_manager_v1", kind_cursor_manager, wp_cursor_shape_manager_v1_version, offsetof(struct window_ids, cursor_manager)},
    {"wl_data_device_manager", kind_data_manager, data_manager_version_used, offsetof(struct window_ids, data_manager)},
};

static bool same_name(struct wire_text text, const char *name) {
    return text.bytes != NULL && strlen(name) == text.length && memcmp(text.bytes, name, text.length) == 0;
}

static void bind_global(struct wayland_window *window, uint32_t name, const struct known_global *global, uint32_t offered) {
    uint32_t slot;
    memcpy(&slot, (uint8_t *)&window->ids + global->field, sizeof slot);
    if (slot != 0) {
        return;
    }
    uint32_t version = offered < global->version ? offered : global->version;
    slot = window_new_id(window, global->kind);
    memcpy((uint8_t *)&window->ids + global->field, &slot, sizeof slot);
    wire_begin(&window->wire, window->ids.registry, wl_registry_bind);
    wire_uint(&window->wire, name);
    wire_string(&window->wire, global->name);
    wire_uint(&window->wire, version);
    wire_uint(&window->wire, slot);
    wire_end(&window->wire);
    window->seat_version = global->kind == kind_seat ? version : window->seat_version;
    window->compositor_version = global->kind == kind_compositor ? version : window->compositor_version;
}

void registry_global(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode != wl_registry_global_event) {
        return;
    }
    uint32_t name = message_uint(message);
    struct wire_text interface = message_string(message);
    uint32_t offered = message_uint(message);
    for (size_t index = 0; index < sizeof known / sizeof known[0] && !message->bad; index++) {
        if (same_name(interface, known[index].name)) {
            bind_global(window, name, &known[index], offered);
        }
    }
}

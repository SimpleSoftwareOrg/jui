#define _GNU_SOURCE 1

#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "platform/linux/wayland/src/internal.h"

enum { evdev_offset = 8, rate_unit_ms = 1000 };

static const char *const modifier_names[] = {"Shift", "Control", "Mod1", "Mod4"};
static const uint32_t modifier_bits[] = {wayland_shift, wayland_control, wayland_alt, wayland_super};

void keyboard_release(struct window_keys *keys) {
    if (xkb_loaded()) {
        xkb_compose_state_unref(keys->compose);
        xkb_compose_table_unref(keys->table);
        xkb_state_unref(keys->state);
        xkb_keymap_unref(keys->keymap);
        xkb_context_unref(keys->context);
    }
    *keys = (struct window_keys){0};
}

static void open_compose(struct window_keys *keys) {
    const char *locale = getenv("LC_ALL");
    locale = locale == NULL || locale[0] == 0 ? getenv("LC_CTYPE") : locale;
    locale = locale == NULL || locale[0] == 0 ? getenv("LANG") : locale;
    locale = locale == NULL || locale[0] == 0 ? "C" : locale;
    keys->table = xkb_compose_table_new_from_locale(keys->context, locale, XKB_COMPOSE_COMPILE_NO_FLAGS);
    keys->compose = keys->table == NULL ? NULL : xkb_compose_state_new(keys->table, XKB_COMPOSE_STATE_NO_FLAGS);
}

static void read_keymap(struct wayland_window *window, struct wire_message *message) {
    uint32_t format = message_uint(message);
    uint32_t size = message_uint(message);
    int file = wire_take_fd(&window->wire);
    struct window_keys *keys = &window->keys;
    if (file < 0 || format != wl_keyboard_keymap_format_xkb_v1 || size == 0 || !xkb_loaded()) {
        if (file >= 0) {
            close(file);
        }
        return;
    }
    char *text = mmap(NULL, size, PROT_READ, MAP_PRIVATE, file, 0);
    close(file);
    if (text == MAP_FAILED) {
        return;
    }
    uint32_t repeat_rate = keys->repeat_rate;
    uint32_t repeat_delay = keys->repeat_delay;
    keyboard_release(keys);
    keys->repeat_rate = repeat_rate;
    keys->repeat_delay = repeat_delay;
    keys->context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    keys->keymap = keys->context == NULL ? NULL : xkb_keymap_new_from_buffer(keys->context, text, strnlen(text, size), XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    munmap(text, size);
    keys->state = keys->keymap == NULL ? NULL : xkb_state_new(keys->keymap);
    if (keys->context != NULL) {
        open_compose(keys);
    }
}

static uint32_t active_modifiers(struct window_keys *keys) {
    uint32_t active = 0;
    for (size_t index = 0; index < sizeof modifier_bits / sizeof modifier_bits[0]; index++) {
        bool active_now = xkb_state_mod_name_is_active(keys->state, modifier_names[index], XKB_STATE_MODS_EFFECTIVE) > 0;
        active |= active_now ? modifier_bits[index] : 0;
    }
    return active;
}

static void read_modifiers(struct wayland_window *window, struct wire_message *message) {
    message_uint(message);
    uint32_t depressed = message_uint(message);
    uint32_t latched = message_uint(message);
    uint32_t locked = message_uint(message);
    uint32_t group = message_uint(message);
    struct window_keys *keys = &window->keys;
    if (keys->state != NULL) {
        xkb_state_update_mask(keys->state, depressed, latched, locked, 0, 0, group);
        keys->modifiers = active_modifiers(keys);
    }
}

static bool composed(struct window_keys *keys, xkb_keysym_t *symbol, struct wayland_input *input) {
    if (keys->compose == NULL || xkb_compose_state_feed(keys->compose, *symbol) != XKB_COMPOSE_FEED_ACCEPTED) {
        return false;
    }
    enum xkb_compose_status status = xkb_compose_state_get_status(keys->compose);
    if (status == XKB_COMPOSE_COMPOSING) {
        *symbol = XKB_KEY_NoSymbol;
        return true;
    }
    if (status == XKB_COMPOSE_COMPOSED) {
        *symbol = xkb_compose_state_get_one_sym(keys->compose);
        int written = xkb_compose_state_get_utf8(keys->compose, input->text, sizeof input->text);
        input->length = written > 0 && (size_t)written < sizeof input->text ? (uint32_t)written : 0;
        xkb_compose_state_reset(keys->compose);
        return true;
    }
    if (status == XKB_COMPOSE_CANCELLED) {
        xkb_compose_state_reset(keys->compose);
        *symbol = XKB_KEY_NoSymbol;
        return true;
    }
    return false;
}

static void emit_key(struct wayland_window *window, uint32_t code, bool repeated) {
    struct window_keys *keys = &window->keys;
    struct wayland_input input = {.kind = wayland_input_key, .pressed = true, .repeated = repeated, .modifiers = keys->modifiers};
    xkb_keysym_t symbol = xkb_state_key_get_one_sym(keys->state, code);
    if (!composed(keys, &symbol, &input)) {
        int written = xkb_state_key_get_utf8(keys->state, code, input.text, sizeof input.text);
        input.length = written > 0 && (size_t)written < sizeof input.text ? (uint32_t)written : 0;
    }
    if (symbol == XKB_KEY_NoSymbol) {
        return;
    }
    input.keysym = symbol;
    input.button = code;
    window_push(window, &input);
}

static void release_key(struct wayland_window *window, uint32_t code) {
    struct wayland_input input = {.kind = wayland_input_key, .pressed = false, .modifiers = window->keys.modifiers, .button = code};
    input.keysym = xkb_state_key_get_one_sym(window->keys.state, code);
    if (input.keysym != XKB_KEY_NoSymbol) {
        window_push(window, &input);
    }
}

static void press_key(struct wayland_window *window, uint32_t code, bool pressed) {
    struct window_keys *keys = &window->keys;
    if (keys->state == NULL) {
        return;
    }
    if (!pressed) {
        keys->repeat_key = keys->repeat_key == code ? 0 : keys->repeat_key;
        release_key(window, code);
        return;
    }
    emit_key(window, code, false);
    bool repeats = keys->repeat_rate > 0 && xkb_keymap_key_repeats(keys->keymap, code) != 0;
    keys->repeat_key = repeats ? code : 0;
    keys->repeat_at = window_now_ms() + keys->repeat_delay;
}

void keyboard_repeat(struct wayland_window *window) {
    struct window_keys *keys = &window->keys;
    if (keys->repeat_key == 0 || window_now_ms() < keys->repeat_at) {
        return;
    }
    emit_key(window, keys->repeat_key, true);
    keys->repeat_at = window_now_ms() + rate_unit_ms / keys->repeat_rate;
}

static void focus(struct wayland_window *window, bool entered) {
    struct wayland_input input = {.kind = wayland_input_focus, .pressed = entered};
    window->keys.repeat_key = 0;
    window_push(window, &input);
}

void keyboard_event(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode == wl_keyboard_keymap_event) {
        read_keymap(window, message);
    } else if (message->opcode == wl_keyboard_enter_event || message->opcode == wl_keyboard_leave_event) {
        window->input_serial = message_uint(message);
        focus(window, message->opcode == wl_keyboard_enter_event);
    } else if (message->opcode == wl_keyboard_key_event) {
        window->input_serial = message_uint(message);
        message_uint(message);
        uint32_t code = message_uint(message) + evdev_offset;
        press_key(window, code, message_uint(message) != wl_keyboard_key_state_released);
    } else if (message->opcode == wl_keyboard_modifiers_event) {
        read_modifiers(window, message);
    } else if (message->opcode == wl_keyboard_repeat_info_event) {
        int32_t rate = message_int(message);
        int32_t delay = message_int(message);
        window->keys.repeat_rate = rate > 0 ? (uint32_t)rate : 0;
        window->keys.repeat_delay = delay > 0 ? (uint32_t)delay : 0;
    }
}

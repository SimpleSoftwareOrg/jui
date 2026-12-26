#ifndef JUI_PLATFORM_ANDROID_INPUT_INPUT_H
#define JUI_PLATFORM_ANDROID_INPUT_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "records/records.h"

enum input_limits { input_inbox_bytes = 16384, input_unidentified = 0, input_subpixels = 64, input_key_repeated = 1 };

enum input_route_limits { input_route_depth = 8, input_route_bytes = 256 };
enum input_route_how { input_route_push, input_route_replace, input_route_pop };

enum input_android_action {
    input_action_down = 0,
    input_action_up = 1,
    input_action_move = 2,
    input_action_cancel = 3,
    input_action_outside = 4,
    input_action_pointer_down = 5,
    input_action_pointer_up = 6,
    input_action_hover_move = 7,
    input_action_scroll = 8
};

enum input_android_tool { input_tool_finger = 1, input_tool_stylus = 2, input_tool_mouse = 3 };

enum input_android_meta {
    input_meta_shift = 0x1,
    input_meta_alt = 0x2,
    input_meta_control = 0x1000,
    input_meta_meta = 0x10000,
    input_meta_caps_lock = 0x100000
};

struct input_pointer {
    uint64_t time;
    uint32_t action;
    uint32_t pointer;
    float across;
    float down;
    float scroll_across;
    float scroll_down;
    uint32_t buttons;
    uint32_t tool;
    uint32_t meta;
};

struct input_key {
    uint64_t time;
    bool pressed;
    uint32_t keycode;
    uint32_t meta;
    uint32_t repeat;
};

enum input_text_phase {
    input_text_commit = records_text_commit,
    input_text_preedit = records_text_preedit,
    input_text_delete_surrounding = 3,
    input_text_selection = 4,
    input_text_compose_region = 5,
    input_text_phase_limit = 6
};

enum input_ime_phase { input_ime_key_down = 6, input_ime_key_up = 7 };

enum input_edit_limits { input_edit_header_bytes = 36 };

struct input_text {
    uint64_t time;
    uint32_t phase;
    uint32_t first;
    uint32_t second;
    const uint8_t *bytes;
    uint32_t length;
};

struct input_edit {
    uint32_t edits;
    uint32_t typed;
    uint32_t field;
    uint32_t flags;
    uint32_t selection_start;
    uint32_t selection_end;
    uint32_t compose_start;
    uint32_t compose_end;
    const uint8_t *text;
    uint32_t length;
};

struct input_viewport {
    uint64_t time;
    uint32_t width;
    uint32_t height;
    uint32_t density;
    uint32_t device;
};

struct input_inbox {
    uint8_t bytes[input_inbox_bytes];
    RecordsWriter writer;
    uint32_t sequence;
    uint32_t dropped;
    uint32_t typed;
};

struct input_routes {
    uint8_t text[input_route_depth][input_route_bytes];
    uint32_t lengths[input_route_depth];
    uint32_t count;
    uint8_t base[input_route_bytes];
    uint32_t base_length;
};

uint32_t input_key_code(uint32_t keycode, uint32_t meta);
uint32_t input_modifiers(uint32_t meta);
uint32_t input_pointer_phase(uint32_t action);
static inline void input_inbox_reset(struct input_inbox *inbox, uint32_t first_sequence) {
    inbox->sequence = first_sequence;
    records_writer_open(&inbox->writer, inbox->bytes, input_inbox_bytes, first_sequence);
}
bool input_write_pointer(struct input_inbox *inbox, const struct input_pointer *pointer);
bool input_write_key(struct input_inbox *inbox, const struct input_key *key);
bool input_write_text(struct input_inbox *inbox, const struct input_text *text);
bool input_write_press(struct input_inbox *inbox, const struct input_key *key);
bool input_write_ime(struct input_inbox *inbox, const struct input_text *text);
uint32_t input_edit_pack(const struct input_edit *edit, uint8_t *bytes, uint32_t capacity);
bool input_write_viewport(struct input_inbox *inbox, const struct input_viewport *viewport);
static inline uint32_t input_inbox_used(const struct input_inbox *inbox) {
    return inbox->writer.used;
}
bool input_write_route(struct input_inbox *inbox, uint64_t time, const uint8_t *text, uint32_t length);
bool input_write_action(struct input_inbox *inbox, uint64_t time, uint32_t node, uint32_t action);
void input_route_changed(struct input_routes *routes, uint32_t how, const uint8_t *text, uint32_t length);
bool input_route_back(struct input_routes *routes, struct input_inbox *inbox, uint64_t time);

#endif

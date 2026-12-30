#include "platform/linux/input/input.h"

#include "platform/native/keys/keys.h"

enum {
    keysym_first_visible = 0x20,
    keysym_last_ascii = 0x7e,
    keysym_first_latin = 0xa0,
    keysym_last_latin = 0xff,
    keysym_unicode_flag = 0x1000000,
    keysym_unicode_first = 0x1000100,
    keysym_unicode_last = 0x110ffff,
    keysym_function_one = 0xffbe,
    keysym_function_twelve = 0xffc9,
    first_visible = 0x20,
    delete_code = 0x7f,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    six_bits = 6,
    low_six = 0x3f,
    lead_two = 0xc0,
    lead_three = 0xe0,
    lead_four = 0xf0,
    lead_two_bits = 0x1f,
    lead_three_bits = 0x0f,
    lead_four_bits = 0x07,
    key_pair = 2,
    command_modifiers = wayland_control | wayland_super,
    row_top_first = 24,
    row_home_first = 38,
    row_bottom_first = 52
};

static const uint8_t row_top[] = {'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p'};
static const uint8_t row_home[] = {'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l'};
static const uint8_t row_bottom[] = {'z', 'x', 'c', 'v', 'b', 'n', 'm'};

static const uint32_t named_keysyms[][key_pair] = {
    {0xff0d, platform_key_enter},     {0xff8d, platform_key_enter},     {0xff08, platform_key_backspace}, {0xffff, platform_key_delete},
    {0xff9f, platform_key_delete},    {0xff09, platform_key_tab},       {0xfe20, platform_key_tab},       {0xff1b, platform_key_escape},
    {0xff51, platform_key_left},      {0xff96, platform_key_left},      {0xff53, platform_key_right},     {0xff98, platform_key_right},
    {0xff52, platform_key_up},        {0xff97, platform_key_up},        {0xff54, platform_key_down},      {0xff99, platform_key_down},
    {0xff50, platform_key_home},      {0xff95, platform_key_home},      {0xff57, platform_key_end},       {0xff9c, platform_key_end},
    {0xff55, platform_key_page_up},   {0xff9a, platform_key_page_up},   {0xff56, platform_key_page_down}, {0xff9b, platform_key_page_down},
    {0xff63, platform_key_insert},    {0xff9e, platform_key_insert},    {0xffe5, platform_key_caps_lock}, {0xffe1, platform_key_shift},
    {0xffe2, platform_key_shift},     {0xffe3, platform_key_control},   {0xffe4, platform_key_control},   {0xffe9, platform_key_alt},
    {0xffea, platform_key_alt},       {0xfe03, platform_key_alt},       {0xffe7, platform_key_meta},      {0xffe8, platform_key_meta},
    {0xffeb, platform_key_meta},      {0xffec, platform_key_meta},      {0xff67, platform_key_context_menu},
};

static uint32_t named(uint32_t keysym) {
    if (keysym >= keysym_function_one && keysym <= keysym_function_twelve) {
        return records_key_named_base + platform_key_f1 + (keysym - keysym_function_one);
    }
    for (uint32_t i = 0; i < sizeof named_keysyms / sizeof named_keysyms[0]; i++) {
        if (named_keysyms[i][0] == keysym) {
            return records_key_named_base + named_keysyms[i][1];
        }
    }
    return 0;
}

static uint32_t lead_bits(uint8_t byte) {
    if (byte >= lead_four) {
        return byte & lead_four_bits;
    }
    return byte >= lead_three ? byte & lead_three_bits : byte & lead_two_bits;
}

static uint32_t only_scalar(const char *text, uint32_t length) {
    const uint8_t *bytes = (const uint8_t *)text;
    uint32_t point = length > 0 ? lead_bits(bytes[0]) : 0u;
    bool single = length > 0 && (bytes[0] < continuation_mark || bytes[0] >= lead_two);
    for (uint32_t i = 1; single && i < length; i++) {
        single = (bytes[i] & continuation_mask) == continuation_mark;
        point = point << six_bits | (bytes[i] & low_six);
    }
    return single && point >= first_visible && point != delete_code ? point : 0u;
}

static uint32_t unicode(uint32_t keysym) {
    if ((keysym >= keysym_first_visible && keysym <= keysym_last_ascii) || (keysym >= keysym_first_latin && keysym <= keysym_last_latin)) {
        return keysym;
    }
    return keysym >= keysym_unicode_first && keysym <= keysym_unicode_last ? keysym - keysym_unicode_flag : 0u;
}

static uint32_t latin_at(uint32_t button) {
    if (button >= row_top_first && button < row_top_first + sizeof row_top) {
        return row_top[button - row_top_first];
    }
    if (button >= row_home_first && button < row_home_first + sizeof row_home) {
        return row_home[button - row_home_first];
    }
    if (button >= row_bottom_first && button < row_bottom_first + sizeof row_bottom) {
        return row_bottom[button - row_bottom_first];
    }
    return 0u;
}

uint32_t linux_input_key_code(const struct wayland_input *event) {
    uint32_t code = named(event->keysym);
    if (code == 0) {
        code = unicode(event->keysym);
    }
    if (code == 0) {
        code = only_scalar(event->text, event->length);
    }
    bool command = (event->modifiers & command_modifiers) != 0;
    if (command && code > keysym_last_latin && code < records_key_named_base) {
        uint32_t latin = latin_at(event->button);
        return latin != 0 ? latin : code;
    }
    return code;
}

bool linux_input_moves_focus(const struct wayland_input *event) {
    if (event->kind == wayland_input_button) {
        return event->pressed;
    }
    uint32_t code = event->kind == wayland_input_key && event->pressed ? linux_input_key_code(event) : 0;
    return code == records_key_named_base + platform_key_tab || code == records_key_named_base + platform_key_enter;
}

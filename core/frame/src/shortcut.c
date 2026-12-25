#include "context.h"

#include "core/frame/refuse.h"
#include <string.h>

enum {
    upper_a = 'A',
    upper_z = 'Z',
    letter_case = 'a' - 'A',
    plus_sign = '+',
    function_letter = 'f',
    decimal_base = 10,
    function_last = 12,
    function_shortest = 2,
    function_longest = 3,
    zero_digit = '0',
    ascii_end = 0x80,
    word_cap = 16
};

static const char modifier_names[] = "ctrl\0control\0shift\0alt\0option\0meta\0cmd\0command\0super\0mod\0primary\0";
static const uint16_t modifier_values[] = {
    records_modifier_control, records_modifier_control, records_modifier_shift, records_modifier_alt, records_modifier_alt,
    records_modifier_meta,    records_modifier_meta,    records_modifier_meta,  records_modifier_meta, jui_shortcut_primary,
    jui_shortcut_primary,
};

static const char key_names[] =
    "enter\0escape\0esc\0delete\0del\0backspace\0insert\0home\0end\0pageup\0pagedown\0arrowup\0up\0arrowdown\0down\0"
    "arrowleft\0left\0arrowright\0right\0";
static const uint16_t key_values[] = {
    records_named_enter,      records_named_escape,     records_named_escape,     records_named_delete,     records_named_delete,
    records_named_backspace,  records_named_insert,     records_named_home,       records_named_end,        records_named_page_up,
    records_named_page_down,  records_named_arrow_up,   records_named_arrow_up,   records_named_arrow_down, records_named_arrow_down,
    records_named_arrow_left, records_named_arrow_left, records_named_arrow_right, records_named_arrow_right,
};

static uint32_t lower(uint32_t code) {
    return code >= upper_a && code <= upper_z ? code + letter_case : code;
}

static bool word_is(JuiBytes token, const char *name) {
    size_t length = strlen(name);
    if (token.length != length || length > word_cap) {
        return false;
    }
    for (uint32_t i = 0; i < token.length; i++) {
        uint8_t expected = 0;
        memcpy(&expected, name + i, sizeof expected);
        if (lower(token.bytes[i]) != expected) {
            return false;
        }
    }
    return true;
}

static uint32_t lookup(JuiBytes token, const char *names, const uint16_t *values, uint32_t count) {
    const char *word = names;
    for (uint32_t i = 0; i < count; i++) {
        if (word_is(token, word)) {
            return values[i];
        }
        word += strlen(word) + 1;
    }
    return jui_row_none;
}

static uint32_t function_key(JuiBytes token) {
    if (token.length < function_shortest || token.length > function_longest || lower(token.bytes[0]) != function_letter) {
        return jui_row_none;
    }
    uint32_t number = 0;
    for (uint32_t i = 1; i < token.length; i++) {
        uint32_t digit = token.bytes[i];
        digit = digit >= zero_digit ? digit - zero_digit : decimal_base;
        number = digit < decimal_base ? number * decimal_base + digit : function_last + 1;
    }
    return number >= 1 && number <= function_last ? records_named_f1 + number - 1 : jui_row_none;
}


static uint32_t key_code(JuiBytes token) {
    uint32_t named = lookup(token, key_names, key_values, sizeof key_values / sizeof key_values[0]);
    named = named != jui_row_none ? named : function_key(token);
    if (named != jui_row_none) {
        return records_key_named_base + named;
    }
    if (word_is(token, "space")) {
        return ' ';
    }
    return token.length == 1 && token.bytes[0] < ascii_end ? lower(token.bytes[0]) : jui_row_none;
}

static JuiBytes next_token(JuiBytes text, uint32_t *offset) {
    uint32_t start = *offset;
    uint32_t end = start;
    while (end < text.length && (text.bytes[end] != plus_sign || end == start)) {
        end++;
    }
    *offset = end + 1;
    JuiBytes token = {text.bytes + start, end - start};
    return token;
}

static bool parse(JuiBytes text, JuiShortcut *shortcut) {
    uint32_t offset = 0;
    shortcut->modifiers = 0;
    JuiBytes token = next_token(text, &offset);
    while (offset < text.length) {
        uint32_t modifier = lookup(token, modifier_names, modifier_values, sizeof modifier_values / sizeof modifier_values[0]);
        if (modifier == jui_row_none) {
            return false;
        }
        shortcut->modifiers |= modifier;
        token = next_token(text, &offset);
    }
    shortcut->code = key_code(token);
    return token.length > 0 && shortcut->code != jui_row_none;
}

void sdk_shortcut(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiShortcut shortcut = {node, 0, 0};
    if (!parse(context_text(node, slot), &shortcut)) {
        return;
    }
    if (frame->shortcut_count >= jui_shortcut_cap) {
        jui_frame_refuse(frame, jui_limit_shortcuts, jui_shortcut_cap, node);
        return;
    }
    frame->shortcuts[frame->shortcut_count] = shortcut;
    frame->shortcut_count++;
}

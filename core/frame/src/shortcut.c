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

typedef struct {
    const char *name;
    uint32_t value;
} Word;

static const Word modifier_words[] = {
    {"ctrl", records_modifier_control}, {"control", records_modifier_control}, {"shift", records_modifier_shift},
    {"alt", records_modifier_alt},      {"option", records_modifier_alt},      {"meta", records_modifier_meta},
    {"cmd", records_modifier_meta},     {"command", records_modifier_meta},    {"super", records_modifier_meta},
    {"mod", jui_shortcut_primary},      {"primary", jui_shortcut_primary},
};

static const Word key_words[] = {
    {"enter", records_named_enter},         {"escape", records_named_escape},       {"esc", records_named_escape},
    {"delete", records_named_delete},       {"del", records_named_delete},          {"backspace", records_named_backspace},
    {"insert", records_named_insert},       {"home", records_named_home},           {"end", records_named_end},
    {"pageup", records_named_page_up},      {"pagedown", records_named_page_down},  {"arrowup", records_named_arrow_up},
    {"up", records_named_arrow_up},         {"arrowdown", records_named_arrow_down}, {"down", records_named_arrow_down},
    {"arrowleft", records_named_arrow_left}, {"left", records_named_arrow_left},    {"arrowright", records_named_arrow_right},
    {"right", records_named_arrow_right},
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

static uint32_t lookup(JuiBytes token, const Word *words, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (word_is(token, words[i].name)) {
            return words[i].value;
        }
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
    uint32_t named = lookup(token, key_words, sizeof key_words / sizeof key_words[0]);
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
        uint32_t modifier = lookup(token, modifier_words, sizeof modifier_words / sizeof modifier_words[0]);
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

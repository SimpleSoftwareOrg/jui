#include "platform/android/input/input.h"

#include "platform/native/keys/keys.h"

struct key_pair {
    uint16_t keycode;
    uint16_t code;
};

enum key_ranges {
    keycode_digit_zero = 7,
    keycode_digit_nine = 16,
    keycode_letter_a = 29,
    keycode_letter_z = 54,
    keycode_function_one = 131,
    keycode_function_twelve = 142,
    keycode_back = 4,
    letter_case_step = 32
};

static const struct key_pair named_keys[] = {
    {66, platform_key_enter}, {160, platform_key_enter}, {67, platform_key_backspace}, {112, platform_key_delete},
    {61, platform_key_tab}, {111, platform_key_escape}, {21, platform_key_left}, {22, platform_key_right},
    {19, platform_key_up}, {20, platform_key_down}, {122, platform_key_home}, {123, platform_key_end},
    {92, platform_key_page_up}, {93, platform_key_page_down}, {124, platform_key_insert}, {115, platform_key_caps_lock},
    {59, platform_key_shift}, {60, platform_key_shift}, {113, platform_key_control}, {114, platform_key_control},
    {57, platform_key_alt}, {58, platform_key_alt}, {117, platform_key_meta}, {118, platform_key_meta},
    {82, platform_key_context_menu},
};

static const struct key_pair printable_keys[] = {
    {62, ' '}, {55, ','},  {56, '.'}, {68, '`'}, {69, '-'}, {70, '='}, {71, '['}, {72, ']'},
    {73, '\\'}, {74, ';'}, {75, '\''}, {76, '/'}, {77, '@'}, {81, '+'}, {17, '*'}, {18, '#'},
};

static uint32_t search(const struct key_pair *pairs, uint32_t count, uint32_t keycode) {
    for (uint32_t index = 0; index < count; index++) {
        if (pairs[index].keycode == keycode) {
            return pairs[index].code;
        }
    }
    return UINT32_MAX;
}

static uint32_t letter(uint32_t keycode, uint32_t meta) {
    bool shifted = (meta & input_meta_shift) != 0;
    bool locked = (meta & input_meta_caps_lock) != 0;
    uint32_t lower = 'a' + (keycode - keycode_letter_a);
    return shifted != locked ? lower - letter_case_step : lower;
}

static uint32_t named(uint32_t keycode) {
    if (keycode >= keycode_function_one && keycode <= keycode_function_twelve) {
        return records_key_named_base + platform_key_f1 + (keycode - keycode_function_one);
    }
    uint32_t found = search(named_keys, sizeof named_keys / sizeof named_keys[0], keycode);
    return found == UINT32_MAX ? input_unidentified : records_key_named_base + found;
}

static uint32_t printable(uint32_t keycode, uint32_t meta) {
    if (keycode >= keycode_letter_a && keycode <= keycode_letter_z) {
        return letter(keycode, meta);
    }
    if ((meta & input_meta_shift) != 0) {
        return input_unidentified;
    }
    if (keycode >= keycode_digit_zero && keycode <= keycode_digit_nine) {
        return '0' + (keycode - keycode_digit_zero);
    }
    uint32_t found = search(printable_keys, sizeof printable_keys / sizeof printable_keys[0], keycode);
    return found == UINT32_MAX ? input_unidentified : found;
}

uint32_t input_key_code(uint32_t keycode, uint32_t meta) {
    if (keycode == keycode_back) {
        return records_key_named_base + platform_key_escape;
    }
    uint32_t code = named(keycode);
    return code != input_unidentified ? code : printable(keycode, meta);
}

uint32_t input_modifiers(uint32_t meta) {
    uint32_t modifiers = 0;
    modifiers |= (meta & input_meta_shift) != 0 ? (uint32_t)records_modifier_shift : 0u;
    modifiers |= (meta & input_meta_control) != 0 ? (uint32_t)records_modifier_control : 0u;
    modifiers |= (meta & input_meta_alt) != 0 ? (uint32_t)records_modifier_alt : 0u;
    modifiers |= (meta & input_meta_meta) != 0 ? (uint32_t)records_modifier_meta : 0u;
    return modifiers;
}

uint32_t input_pointer_phase(uint32_t action) {
    switch (action) {
    case input_action_down:
    case input_action_pointer_down:
        return records_pointer_down;
    case input_action_up:
    case input_action_pointer_up:
        return records_pointer_up;
    case input_action_move:
    case input_action_hover_move:
        return records_pointer_move;
    case input_action_scroll:
        return records_pointer_scroll;
    default:
        return records_pointer_cancel;
    }
}

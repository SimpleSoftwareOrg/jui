#include "platform/android/input/input.h"

struct key_pair {
    uint16_t keycode;
    uint16_t code;
};

enum key_names {
    name_enter,
    name_backspace,
    name_delete,
    name_tab,
    name_escape,
    name_left,
    name_right,
    name_up,
    name_down,
    name_home,
    name_end,
    name_page_up,
    name_page_down,
    name_insert,
    name_caps_lock,
    name_shift,
    name_control,
    name_alt,
    name_meta,
    name_context_menu,
    name_first_function
};

enum key_ranges {
    keycode_digit_zero = 7,
    keycode_digit_nine = 16,
    keycode_letter_a = 29,
    keycode_letter_z = 54,
    keycode_function_one = 131,
    keycode_function_twelve = 142,
    keycode_back = 4,
    usage_escape = 0x29,
    letter_case_step = 32
};

static const struct key_pair named_keys[] = {
    {66, name_enter},     {160, name_enter},     {67, name_backspace}, {112, name_delete},   {61, name_tab},
    {111, name_escape},   {21, name_left},       {22, name_right},     {19, name_up},        {20, name_down},
    {122, name_home},     {123, name_end},       {92, name_page_up},   {93, name_page_down}, {124, name_insert},
    {115, name_caps_lock}, {59, name_shift},     {60, name_shift},     {113, name_control},  {114, name_control},
    {57, name_alt},       {58, name_alt},        {117, name_meta},     {118, name_meta},     {82, name_context_menu},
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
        return records_key_named_base + name_first_function + (keycode - keycode_function_one);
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
        return usage_escape;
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

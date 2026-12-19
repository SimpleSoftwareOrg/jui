#include "platform/linux/input/input.h"

enum {
    usage_letter_a = 0x04,
    usage_digit_one = 0x1e,
    usage_digit_zero = 0x27,
    keysym_digit_zero = 0x30,
    keysym_digit_one = 0x31,
    keysym_digit_nine = 0x39,
    keysym_lower_a = 0x61,
    keysym_lower_z = 0x7a,
    keysym_upper_a = 0x41,
    keysym_upper_z = 0x5a,
    usage_pair = 2
};

static const uint32_t named_usages[][usage_pair] = {
    {0xff0d, 0x28}, {0xff8d, 0x28}, {0xff1b, 0x29}, {0xff08, 0x2a}, {0xff09, 0x2b}, {0xfe20, 0x2b}, {0x0020, 0x2c},
    {0xff63, 0x49}, {0xff50, 0x4a}, {0xff55, 0x4b}, {0xffff, 0x4c}, {0xff57, 0x4d}, {0xff56, 0x4e}, {0xff53, 0x4f},
    {0xff51, 0x50}, {0xff54, 0x51}, {0xff52, 0x52}, {0xff95, 0x4a}, {0xff9c, 0x4d}, {0xff9f, 0x4c},
};

static uint32_t named_usage(uint32_t keysym) {
    for (uint32_t i = 0; i < sizeof named_usages / sizeof named_usages[0]; i++) {
        if (named_usages[i][0] == keysym) {
            return named_usages[i][1];
        }
    }
    return 0;
}

uint32_t linux_input_usage(uint32_t keysym) {
    if (keysym >= keysym_lower_a && keysym <= keysym_lower_z) {
        return usage_letter_a + keysym - keysym_lower_a;
    }
    if (keysym >= keysym_upper_a && keysym <= keysym_upper_z) {
        return usage_letter_a + keysym - keysym_upper_a;
    }
    if (keysym >= keysym_digit_one && keysym <= keysym_digit_nine) {
        return usage_digit_one + keysym - keysym_digit_one;
    }
    return keysym == keysym_digit_zero ? (uint32_t)usage_digit_zero : named_usage(keysym);
}

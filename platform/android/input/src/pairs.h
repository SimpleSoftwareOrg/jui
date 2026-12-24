#ifndef JUI_PLATFORM_ANDROID_INPUT_SRC_PAIRS_H
#define JUI_PLATFORM_ANDROID_INPUT_SRC_PAIRS_H

#include <stdint.h>

struct key_pair {
    uint16_t keycode;
    uint16_t code;
};

uint32_t input_pair_code(const struct key_pair *pairs, uint32_t count, uint32_t keycode);

#endif

#include "platform/android/input/src/pairs.h"

uint32_t input_pair_code(const struct key_pair *pairs, uint32_t count, uint32_t keycode) {
    for (uint32_t index = 0; index < count; index++) {
        if (pairs[index].keycode == keycode) {
            return pairs[index].code;
        }
    }
    return UINT32_MAX;
}

#include "parts.h"

enum {
    decimal = 10
};

void pos_put_text(const char *text) {
    for (uint32_t i = 0; text[i] != 0 && sdk_scratch_put((uint8_t)text[i]) != 0; i++) {
    }
}

void pos_put_slot(SdkNode node, uint32_t slot) {
    uint32_t byte = sdk_text_byte(node, slot, 0);
    for (uint32_t i = 1; byte != sdk_byte_end && sdk_scratch_put(byte) != 0; i++) {
        byte = sdk_text_byte(node, slot, i);
    }
}

void pos_put_number(uint32_t value) {
    uint32_t scale = 1;
    while (value / scale >= decimal) {
        scale *= decimal;
    }
    for (; scale > 0; scale /= decimal) {
        (void)sdk_scratch_put('0' + value / scale % decimal);
    }
}

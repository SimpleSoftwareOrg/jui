#include "parts.h"

enum {
    speech_base = 10,
    speech_digits = 11
};

void table_speak_bytes(const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (sdk_scratch_put((uint8_t)text[i]) == 0) {
            return;
        }
    }
}

void table_speak_slot(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

void table_speak_number(uint32_t value) {
    uint32_t scale = 1;
    while (value / scale >= speech_base) {
        scale *= speech_base;
    }
    for (; scale > 0; scale /= speech_base) {
        (void)sdk_scratch_put('0' + value / scale % speech_base);
    }
}

void table_speak_figure(int32_t value, uint32_t precision) {
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    uint32_t unit = 1;
    for (uint32_t i = 0; i < precision; i++) {
        unit *= speech_base;
    }
    if (value < 0) {
        (void)sdk_scratch_put('-');
    }
    table_speak_number(magnitude / unit);
    if (unit == 1) {
        return;
    }
    (void)sdk_scratch_put('.');
    for (uint32_t scale = unit / speech_base; scale > 0; scale /= speech_base) {
        (void)sdk_scratch_put('0' + magnitude % unit / scale % speech_base);
    }
}

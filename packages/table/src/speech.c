#include "parts.h"

enum {
    speech_base = 10,
    speech_digits = 10,
    speech_figure_cap = 32,
    utf8_cont_mask = 0xC0u,
    utf8_cont_tag = 0x80u
};

static uint32_t utf8_slot_end(SdkNode node, uint32_t slot, uint32_t limit) {
    uint32_t end = limit;
    while (end > 0 && (sdk_text_byte(node, slot, end) & utf8_cont_mask) == utf8_cont_tag) {
        end--;
    }
    return end;
}

void table_speak_bytes(const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (sdk_scratch_put((uint8_t)text[i]) == 0) {
            return;
        }
    }
}

void table_speak_fit(const uint8_t *bytes, uint32_t length, uint32_t *room) {
    if (length > *room) {
        *room = 0;
        return;
    }
    table_speak_bytes((const char *)bytes, length);
    *room -= length;
}

void table_speak_slot(SdkNode node, uint32_t slot, uint32_t *room) {
    uint32_t length = sdk_text_copy(node, slot, 0);
    if (length <= *room) {
        *room -= length;
    } else {
        length = *room == table_text_cap ? utf8_slot_end(node, slot, *room) : 0;
        *room = 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(sdk_text_byte(node, slot, i));
    }
}

static void speak_digits(uint32_t value, uint32_t point, bool negative, uint32_t *room) {
    uint8_t text[speech_figure_cap];
    uint32_t start = speech_figure_cap;
    uint32_t place = 0;
    do {
        if (place == point && point > 0) {
            start--;
            text[start] = '.';
        }
        start--;
        text[start] = ('0' + value % speech_base) & UINT8_MAX;
        value /= speech_base;
        place++;
    } while (value > 0 || place <= point);
    if (negative) {
        start--;
        text[start] = '-';
    }
    table_speak_fit(text + start, speech_figure_cap - start, room);
}

void table_speak_number(uint32_t value) {
    uint32_t room = table_text_cap;
    speak_digits(value, 0, false, &room);
}

void table_speak_figure(int32_t value, uint32_t precision, uint32_t *room) {
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    speak_digits(magnitude, precision < speech_digits ? precision : speech_digits - 1, value < 0, room);
}

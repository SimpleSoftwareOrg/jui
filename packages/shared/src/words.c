#include <string.h>

#include "packages/shared/shared.h"

enum {
    word_room = 12,
    tone_words = shared_tone_count - 1,
    sign_words = shared_sign_count
};

static const char tones[tone_words][word_room] = {"quiet", "accent", "success", "warning", "error"};
static const char signs[sign_words][word_room] = {"none", "question", "review",  "waiting", "stuck",  "failed",
                                                  "done", "info",     "account", "machine", "folder", "item"};

static uint32_t word_place(SdkNode node, uint32_t text, const char (*words)[word_room], uint32_t count) {
    uint8_t read[word_room] = {0};
    SdkTextSpan span = {read, word_room, 0};
    uint32_t length = sdk_text_copy(node, text, &span);
    if (length == 0 || length >= word_room || read[length - 1] == 0) {
        return 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (memcmp(read, words[i], word_room) == 0) {
            return i + 1;
        }
    }
    return 0;
}

static uint32_t setting_place(SdkNode node, uint32_t slot, const char (*words)[word_room], uint32_t count) {
    uint32_t place = word_place(node, slot, words, count);
    if (place > 0 || sdk_writes(node, slot) != 0) {
        return place;
    }
    int32_t listed = sdk_number(node, slot);
    return listed > 0 && (uint32_t)listed <= count ? (uint32_t)listed : 0;
}

static uint32_t sign_at(uint32_t place) {
    return place > 0 ? place - 1 : shared_sign_none;
}

uint32_t shared_tone(SdkNode node, uint32_t slot) {
    return setting_place(node, slot, tones, tone_words);
}

uint32_t shared_sign(SdkNode node, uint32_t slot) {
    return sign_at(setting_place(node, slot, signs, sign_words));
}

uint32_t shared_row_tone(SdkNode node, uint32_t slot, uint32_t row) {
    return word_place(node, shared_row_field(node, slot, row, "tone"), tones, tone_words);
}

uint32_t shared_row_sign(SdkNode node, uint32_t slot, uint32_t row) {
    return sign_at(word_place(node, shared_row_field(node, slot, row, "sign"), signs, sign_words));
}

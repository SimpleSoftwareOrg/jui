#ifndef JUI_PACKAGES_SHARED_SHARED_H
#define JUI_PACKAGES_SHARED_SHARED_H

#include <stdbool.h>

#include "core/sdk/sdk.h"

enum {
    shared_tone_plain = 0,
    shared_tone_quiet = 1,
    shared_tone_accent = 2,
    shared_tone_success = 3,
    shared_tone_warning = 4,
    shared_tone_error = 5,
    shared_tone_count = 6
};

enum {
    shared_sign_none = 0,
    shared_sign_question = 1,
    shared_sign_review = 2,
    shared_sign_waiting = 3,
    shared_sign_stuck = 4,
    shared_sign_failed = 5,
    shared_sign_done = 6,
    shared_sign_info = 7,
    shared_sign_account = 8,
    shared_sign_machine = 9,
    shared_sign_folder = 10,
    shared_sign_item = 11,
    shared_sign_count = 12
};

enum {
    shared_icon_basic_count = 59,
    shared_icon_local_bar_enum = 60,
    shared_icon_local_bar = 62,
    shared_icon_none = -1
};

__attribute__((warn_unused_result)) static inline int32_t shared_icon_of(int32_t value) {
    if (value <= 0 || value > shared_icon_local_bar_enum) {
        return shared_icon_none;
    }
    return value <= shared_icon_basic_count ? value - 1 : shared_icon_local_bar;
}

enum {
    shared_letter_bytes = 4,
    shared_utf8_two_bytes = 2,
    shared_utf8_three_bytes = 3,
    shared_utf8_bits = 8,
    shared_utf8_shift = 6,
    shared_utf8_tail_mask = 0x3F,
    shared_utf8_tail = 0x80,
    shared_utf8_byte_mask = 0xFF,
    shared_utf8_one_limit = 0x80,
    shared_utf8_two_limit = 0x800,
    shared_utf8_three_limit = 0x10000,
    shared_utf8_code_max = 0x10FFFF
};

__attribute__((warn_unused_result)) static inline uint32_t shared_encode_letter(uint32_t code, uint8_t *out) {
    if (code == ' ' || code == 0 || code > shared_utf8_code_max) {
        return 0;
    }
    uint32_t bytes = code < shared_utf8_one_limit     ? 1
                     : code < shared_utf8_two_limit   ? shared_utf8_two_bytes
                     : code < shared_utf8_three_limit ? shared_utf8_three_bytes
                                                      : shared_letter_bytes;
    for (uint32_t i = bytes - 1; i > 0; i--) {
        out[i] = (shared_utf8_tail | (code & shared_utf8_tail_mask)) & shared_utf8_byte_mask;
        code >>= shared_utf8_shift;
    }
    uint32_t lead = bytes > 1 ? (shared_utf8_byte_mask << (shared_utf8_bits - bytes)) & shared_utf8_byte_mask : 0;
    out[0] = (lead | code) & shared_utf8_byte_mask;
    return bytes;
}

__attribute__((warn_unused_result)) static inline uint32_t shared_letter_fold(SdkNode node, uint32_t letter, uint8_t *out) {
    uint32_t length = shared_encode_letter(letter, out);
    if (length == 0) {
        return 0;
    }
    SdkTextSpan span = {out, length, 0};
    sdk_text_fold(node, &span);
    return length;
}

__attribute__((warn_unused_result)) static inline bool shared_starts_with(SdkNode node, uint32_t slot, const uint8_t *want,
                                                                          uint32_t length) {
    uint8_t head[shared_letter_bytes];
    SdkTextSpan span = {head, length, 0};
    if (length == 0 || length > shared_letter_bytes || sdk_text_copy(node, slot, &span) < length) {
        return false;
    }
    sdk_text_fold(node, &span);
    for (uint32_t i = 0; i < length; i++) {
        if (head[i] != want[i]) {
            return false;
        }
    }
    return true;
}

__attribute__((warn_unused_result)) uint32_t shared_tone(SdkNode node, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t shared_sign(SdkNode node, uint32_t slot);

__attribute__((warn_unused_result)) uint32_t shared_row_field(SdkNode node, uint32_t slot, uint32_t row, const char *field);
__attribute__((warn_unused_result)) uint32_t shared_row_tone(SdkNode node, uint32_t slot, uint32_t row);
__attribute__((warn_unused_result)) uint32_t shared_row_sign(SdkNode node, uint32_t slot, uint32_t row);

void shared_stub_constrain_children(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize shared_stub_measure(SdkNode node, uint32_t slot, SdkSize max);
void shared_stub_paint(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize shared_stub_measure_all(SdkNode node, uint32_t slot, SdkSize max);
void shared_stub_paint_all(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);

#endif

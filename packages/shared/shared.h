#ifndef JUI_PACKAGES_SHARED_SHARED_H
#define JUI_PACKAGES_SHARED_SHARED_H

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

static inline int32_t shared_icon_of(int32_t value) {
    if (value <= 0 || value > shared_icon_local_bar_enum) {
        return shared_icon_none;
    }
    return value <= shared_icon_basic_count ? value - 1 : shared_icon_local_bar;
}

uint32_t shared_tone(SdkNode node, uint32_t slot);
uint32_t shared_sign(SdkNode node, uint32_t slot);

uint32_t shared_row_field(SdkNode node, uint32_t slot, uint32_t row, const char *field);
uint32_t shared_row_tone(SdkNode node, uint32_t slot, uint32_t row);
uint32_t shared_row_sign(SdkNode node, uint32_t slot, uint32_t row);

void shared_stub_constrain_children(SdkNode node, SdkSize max);
SdkSize shared_stub_measure(SdkNode node, uint32_t slot, SdkSize max);
void shared_stub_paint(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);
SdkSize shared_stub_measure_all(SdkNode node, uint32_t slot, SdkSize max);
void shared_stub_paint_all(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size);

#endif

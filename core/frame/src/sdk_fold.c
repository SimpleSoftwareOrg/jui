#include "context.h"
#include "rt/conv.h"

enum {
    rest_shift = 6,
    rest_least = 0x80,
    rest_bits = 0x3F,
    lead_least = 0xC0,
    lead_last = 0xDF,
    lead_bits = 0x1F,
    step_even = 0,
    step_odd = 1
};

typedef struct {
    uint16_t first;
    uint8_t beyond;
    uint8_t step;
} Capitals;

static const Capitals capitals[] = {
    {'A', 25, 32},          {0xC0, 22, 32},         {0xD8, 6, 32},          {0x100, 55, step_even}, {0x139, 15, step_odd},  {0x14A, 45, step_even},
    {0x179, 5, step_odd},   {0x386, 0, 38},         {0x388, 2, 37},         {0x38C, 0, 64},         {0x38E, 1, 63},         {0x391, 26, 32},
    {0x3C2, 0, step_even},  {0x400, 15, 80},        {0x410, 31, 32},        {0x460, 95, step_even}, {0x4C0, 0, 15},         {0x4C1, 13, step_odd},
    {0x4D0, 95, step_even},
};

static uint32_t small_letter(uint32_t code) {
    for (uint32_t i = 0; i < sizeof capitals / sizeof capitals[0]; i++) {
        uint32_t step = capitals[i].step;
        if (code - capitals[i].first <= capitals[i].beyond) {
            return code + (step > step_odd ? step : (code + step + 1) & 1);
        }
    }
    return code;
}

static void fold_at(uint8_t *place, uint32_t before) {
    uint32_t byte = place[0];
    bool pair = byte >= rest_least && byte < lead_least && before >= lead_least && before <= lead_last;
    if (!pair && byte >= rest_least) {
        return;
    }
    uint32_t code = small_letter(pair ? (before & lead_bits) << rest_shift | (byte & rest_bits) : byte);
    place[0] = conv_low_u8(pair ? rest_least | (code & rest_bits) : code);
    if (pair) {
        place[-1] = (lead_least | code >> rest_shift) & UINT8_MAX;
    }
}

void sdk_text_fold(SdkNode node, const SdkTextSpan *text) {
    uint32_t length = context_span_allowed(node, text) ? text->capacity : 0;
    for (uint32_t i = 0; i < length; i++) {
        fold_at(text->buffer + i, i > 0 ? text->buffer[i - 1] : 0);
    }
}

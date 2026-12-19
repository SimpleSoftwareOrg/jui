#include "parts.h"

enum {
    stub_year = 2026,
    stub_month = 1,
    stub_day = 1
};

uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    uint32_t used = 0;
    for (uint32_t byte = sdk_text_byte(node, slot, 0); used < capacity && byte != sdk_byte_end; byte = sdk_text_byte(node, slot, used)) {
        out[used] = byte & UINT8_MAX;
        used++;
    }
    return used;
}

static void scratch_of(const uint8_t *text, uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length && sdk_scratch_put(text[i]) != 0; i++) {
    }
}

void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length) {
    scratch_of(text, length);
    sdk_write_text(node, slot, sdk_ref_scratch);
}

void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point) {
    scratch_of(text, length);
    sdk_text_draw(node, sdk_ref_scratch, point, sdk_style_body);
}

void form_choose(SdkNode option) {
    (void)option;
}

bool form_chosen(SdkNode option) {
    (void)option;
    return false;
}

FormDate form_today(void) {
    return (FormDate){stub_year, stub_month, stub_day};
}

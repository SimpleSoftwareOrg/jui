#include "parts.h"

enum {
    unix_epoch_year = 1970
};

uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    SdkTextSpan span = {out, capacity, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    return length < capacity ? length : capacity;
}

void form_scratch_of(const uint8_t *text, uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length && sdk_scratch_put(text[i]) != 0; i++) {
    }
}

void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length) {
    form_scratch_of(text, length);
    sdk_write_text(node, slot, sdk_ref_scratch);
}

void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point) {
    form_scratch_of(text, length);
    uint32_t edges = sdk_token(sdk_token_control_padding) * form_halves;
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t inner = width > edges ? width - edges : 0;
    sdk_text_draw_width(node, sdk_ref_scratch, point, sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift);
}

FormDate form_today(void) {
    return form_date_of(form_serial((FormDate){unix_epoch_year, 1, 1}) + sdk_today());
}

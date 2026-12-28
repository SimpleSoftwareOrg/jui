#include "palette.h"

#include "catalog.h"
#include "packages/shared/shared.h"

static uint8_t kept[palette_kept_bytes];

uint8_t *palette_bytes(void) {
    return kept;
}

static bool inside_letter(uint32_t byte) {
    return byte != sdk_byte_end && (byte & palette_letter_mask) == palette_letter_inside;
}

uint32_t palette_copy(SdkNode node, uint32_t slot, uint32_t start, uint32_t end) {
    SdkTextSpan span = {kept + start, end - start, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    uint32_t cut = palette_less(length, end - start);
    while (cut > 0 && cut < length && inside_letter(sdk_text_byte(node, slot, cut))) {
        cut--;
    }
    return cut;
}

void palette_put(uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length && sdk_scratch_put(kept[i]) != 0; i++) {
    }
}

static bool same_bytes(uint32_t place, uint32_t length) {
    uint32_t same = 0;
    while (same < length && kept[same] == kept[palette_query_bytes + place + same]) {
        same++;
    }
    return same == length;
}

static bool label_holds_query(SdkNode node, uint32_t raw) {
    uint32_t query = palette_copy(node, work_palette_query, 0, palette_query_bytes);
    uint32_t label = palette_copy(node, shared_row_field(node, work_palette_rows, raw, "label"), palette_query_bytes, palette_kept_bytes);
    SdkTextSpan all = {kept, palette_query_bytes + label, 0};
    sdk_text_fold(node, &all);
    uint32_t place = 0;
    while (place + query <= label && !same_bytes(place, query)) {
        place++;
    }
    return query == sdk_text_length(node, work_palette_query) && place + query <= label;
}

bool palette_can_enter(SdkNode node, uint32_t raw) {
    bool asked = palette_flag(node, pal_flag_pending | pal_flag_waiting);
    return !asked || palette_flag(node, pal_flag_moved) || label_holds_query(node, raw);
}

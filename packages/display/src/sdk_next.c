#include "parts.h"

uint32_t display_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    SdkTextSpan span = {out, capacity, 0};
    uint32_t length = sdk_text_copy(node, slot, &span);
    return length < capacity ? length : capacity;
}

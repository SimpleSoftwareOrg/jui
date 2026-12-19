#include "parts.h"

uint32_t display_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    uint32_t used = 0;
    for (uint32_t byte = sdk_text_byte(node, slot, 0); used < capacity && byte != sdk_byte_end; byte = sdk_text_byte(node, slot, used)) {
        out[used] = byte & UINT8_MAX;
        used++;
    }
    return used;
}

#include "parts.h"

enum {
    decimal = 10,
    hundred = 100
};

void dock_put(const char *word, uint32_t number) {
    for (uint32_t i = 0; word[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)word[i]);
    }
    for (uint32_t unit = hundred; unit > 0; unit /= decimal) {
        if (number >= unit) {
            (void)sdk_scratch_put('0' + number / unit % decimal);
        }
    }
}

void dock_put_slot(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

bool dock_tell(SdkNode node) {
    SdkTextSpan before = dock_text_room();
    uint32_t length = dock_less(sdk_text_copy(node, dock_dock_change, &before), before.capacity);
    sdk_history_quiet(node);
    sdk_write_text(node, dock_dock_change, sdk_ref_scratch);
    if (sdk_action(node, dock_dock_action) != 0) {
        return true;
    }
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(before.buffer[i]);
    }
    sdk_history_quiet(node);
    sdk_write_text(node, dock_dock_change, sdk_ref_scratch);
    return false;
}

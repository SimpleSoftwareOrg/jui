#include "packages/shared/shared.h"

uint32_t shared_row_field(SdkNode node, uint32_t slot, uint32_t row, const char *field) {
    uint32_t kept = 0;
    sdk_scratch_clear();
    for (const char *letter = field; *letter != 0; letter++) {
        kept = sdk_scratch_put((uint8_t)*letter);
    }
    (void)kept;
    sdk_row_key(node, sdk_ref_scratch);
    return sdk_row_field(node, slot, row);
}

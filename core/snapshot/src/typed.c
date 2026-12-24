#include "internal.h"

#include <stddef.h>
#include <string.h>

enum { typed_head = offsetof(JuiTyped, fields) };

uint32_t snapshot_typed_size(const JuiSnapshotHistory *saved) {
    uint32_t fields = 0;
    while (fields < jui_typed_fields && fields < saved->typed) {
        fields++;
    }
    return fields == 0 ? 0 : typed_head + fields * sizeof(JuiTypedField);
}

bool snapshot_typed_restore(JuiTyped *typed, const uint8_t *bytes, uint32_t size) {
    memcpy(typed, bytes, size);
    typed->stale = true;
    bool fits = true;
    for (uint32_t i = 0; i < jui_typed_fields; i++) {
        fits = fits && typed->fields[i].length <= jui_typed_path;
    }
    return fits;
}

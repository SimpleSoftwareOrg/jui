#include <stddef.h>

#include "route.h"

static const uint64_t names_basis = 1469598103934665603u;

static uint64_t name_key(uint32_t slot, JuiBytes name) {
    return jui_bytes_mix(route_mix_word(names_basis, slot), name);
}

bool jui_eval_names_has_raw(const JuiRouteNames *names, uint32_t slot, const uint8_t *bytes, uint32_t length) {
    uint64_t key = name_key(slot, (JuiBytes){bytes, length});
    for (uint32_t i = 0; names != NULL && i < names->count && i < jui_route_name_cap; i++) {
        if (names->slot[i] == slot && names->key[i] == key) {
            return true;
        }
    }
    return false;
}

__attribute__((minsize)) void jui_eval_names_add_raw(JuiRouteNames *names, uint32_t slot, const uint8_t *bytes, uint32_t length) {
    if (length == 0 || jui_eval_names_has_raw(names, slot, bytes, length)) {
        return;
    }
    if (names->count >= jui_route_name_cap) {
        names->dropped++;
        return;
    }
    names->slot[names->count] = slot;
    names->key[names->count] = name_key(slot, (JuiBytes){bytes, length});
    names->count++;
}

void jui_eval_names_drop(JuiRouteNames *names, uint32_t slot) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < names->count && i < jui_route_name_cap; i++) {
        names->slot[kept] = names->slot[i];
        names->key[kept] = names->key[i];
        kept += names->slot[i] == slot ? 0 : 1;
    }
    names->count = kept;
}

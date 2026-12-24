#include <string.h>

#include "core/src/internal.h"

uint32_t core_address(const void *pointer) {
    uintptr_t value = 0;
    memcpy(&value, &pointer, sizeof value);
    return value <= UINT32_MAX ? jui_low_half(value) : 0;
}

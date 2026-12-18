#include "bounds.h"

uint32_t bounds_package(uint32_t slot, uintptr_t address, uint32_t length) {
    (void)slot;
    return address != 0 && length > 0;
}

uint32_t bounds_function(uint32_t slot, uintptr_t function) {
    (void)slot;
    return function != 0;
}

#ifndef JUI_PACKAGES_BOUNDS_H
#define JUI_PACKAGES_BOUNDS_H

#include <stdint.h>

uint32_t bounds_package(uint32_t slot, uintptr_t address, uint32_t length);
uint32_t bounds_function(uint32_t slot, uintptr_t function);

#endif

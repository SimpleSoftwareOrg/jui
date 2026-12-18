#include "bounds.h"

#include "windows.h"

uint32_t bounds_package(uint32_t slot, uintptr_t address, uint32_t length) {
    if (slot >= window_package_count) {
        return 0;
    }
    const PackageWindow *window = &package_windows[slot];
    return address >= window->memory_first && address <= window->memory_end && length <= window->memory_end - address;
}

uint32_t bounds_function(uint32_t slot, uintptr_t function) {
    if (slot >= window_package_count) {
        return 0;
    }
    return function >= package_windows[slot].table_first && function < package_windows[slot].table_end;
}

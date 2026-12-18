#ifndef JUI_PACKAGES_LOADER_H
#define JUI_PACKAGES_LOADER_H

#include <stdint.h>

typedef struct {
    uint32_t status;
    uint64_t heap_bytes;
} LoadResult;

LoadResult loader_load(const char *directory, uint32_t slot);

#endif

#include "loader.h"

#include "core.h"

uint32_t core_load_static(uint32_t slot);

LoadResult loader_load(const char *directory, uint32_t slot) {
    (void)directory;
    return (LoadResult){core_load_static(slot), 0};
}

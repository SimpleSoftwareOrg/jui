#include "heap.h"

#include <malloc.h>

uint64_t heap_in_use(void) {
    struct mallinfo info = mallinfo();
    return (uint64_t)info.uordblks + (uint64_t)info.hblkhd;
}

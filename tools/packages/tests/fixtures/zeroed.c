#include <stdint.h>

enum {
    pool_words = 512
};

static uint32_t pool[pool_words];

uint32_t zeroed_package(void) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < pool_words; index++) {
        used += pool[index] != 0;
        pool[index] = index + 1;
    }
    return used;
}

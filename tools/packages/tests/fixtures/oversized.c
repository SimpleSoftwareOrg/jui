#include <stdint.h>

enum {
    pool_words = 4096
};

static uint32_t pool[pool_words];

uint32_t oversized_package(uint32_t index) {
    pool[index % pool_words]++;
    return pool[index % pool_words];
}

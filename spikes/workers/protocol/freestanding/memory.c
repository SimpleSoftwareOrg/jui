#include <string.h>

void *memcpy(void *destination, const void *source, size_t length) {
    __builtin_memcpy(destination, source, length);
    return destination;
}

void *memset(void *destination, int value, size_t length) {
    __builtin_memset(destination, value, length);
    return destination;
}

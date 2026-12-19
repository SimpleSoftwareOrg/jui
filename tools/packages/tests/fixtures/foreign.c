#include <stdint.h>

uint32_t outside_symbol(uint32_t value);

uint32_t foreign_package(void) {
    return outside_symbol(1);
}

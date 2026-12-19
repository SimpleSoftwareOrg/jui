#include <stdint.h>

uint32_t sdk_token(uint32_t token);

static uint32_t scratch[16];

uint32_t fits_package(void) {
    scratch[0] = sdk_token(1);
    return scratch[0];
}

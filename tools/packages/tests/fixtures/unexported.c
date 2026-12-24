#include <stdint.h>

uint32_t sdk_token(uint32_t token);
uint32_t sdk_left_out(uint32_t value);

uint32_t unexported_package(void) {
    return sdk_left_out(sdk_token(1));
}

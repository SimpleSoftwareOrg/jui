#include <stdint.h>

enum {
    frame_bytes = 2048
};

uint32_t sdk_token(uint32_t token);

uint32_t deep_package(uint32_t index) {
    volatile uint8_t frame[frame_bytes];
    frame[index % frame_bytes] = (uint8_t)sdk_token(index);
    return frame[(index + 1) % frame_bytes];
}

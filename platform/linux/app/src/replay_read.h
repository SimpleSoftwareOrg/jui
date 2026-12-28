#ifndef JUI_PLATFORM_LINUX_APP_REPLAY_READ_H
#define JUI_PLATFORM_LINUX_APP_REPLAY_READ_H

#include <stdbool.h>
#include <stdint.h>

bool replay_read_whole(const char *path, uint8_t *out, uint32_t capacity, uint32_t *length);

#endif

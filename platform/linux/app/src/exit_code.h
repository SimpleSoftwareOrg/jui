#ifndef JUI_PLATFORM_LINUX_APP_EXIT_CODE_H
#define JUI_PLATFORM_LINUX_APP_EXIT_CODE_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/launch/launch.h"

int32_t exit_code_pick(int32_t stored, int32_t candidate, bool stopping);

#endif

#ifndef JUI_PLATFORM_LINUX_APP_WHEEL_H
#define JUI_PLATFORM_LINUX_APP_WHEEL_H

#include <stdbool.h>

#include "platform/linux/wayland/wayland.h"

bool app_wheel_inputs(const char *argument, struct wayland_size window, struct wayland_input *move, struct wayland_input *scroll);

#endif

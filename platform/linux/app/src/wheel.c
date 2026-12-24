#include "platform/linux/app/src/wheel.h"

#include <stdint.h>
#include <stdlib.h>

#include "platform/linux/app/src/app.h"

enum { wheel_decimal = 10, wheel_line = 640, wheel_lines_most = 100 };

static bool number(const char **rest, long *value) {
    char *end = NULL;
    *value = strtol(*rest, &end, wheel_decimal);
    bool read = end != *rest;
    *rest = end;
    return read;
}

static bool within(long value, long from, long below) {
    return value >= from && value < below;
}

bool app_wheel_inputs(const char *argument, struct wayland_size window, struct wayland_input *move, struct wayland_input *scroll) {
    long lines = 0;
    long across = window.width / 2;
    long down = window.height / 2;
    const char *rest = argument;
    if (!number(&rest, &lines) || (*rest != 0 && !(number(&rest, &across) && number(&rest, &down))) || *rest != 0) {
        return false;
    }
    if (lines == 0 || !within(lines, -wheel_lines_most, wheel_lines_most + 1) || !within(across, 0, window.width) ||
        !within(down, 0, window.height)) {
        return false;
    }
    *move = (struct wayland_input){.kind = wayland_input_move, .across = (int32_t)across * app_subpixel, .down = (int32_t)down * app_subpixel};
    *scroll = *move;
    scroll->kind = wayland_input_scroll;
    scroll->caret = (int32_t)lines * wheel_line;
    return true;
}

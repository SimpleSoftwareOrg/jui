#include "platform/linux/app/src/exit_code.h"

static uint32_t exit_code_rank(int32_t code) {
    switch (code) {
    case launch_exit_bad_args:
        return 4;
    case launch_exit_setup_failed:
        return 3;
    case launch_exit_connect_failed:
    case launch_exit_disconnected:
        return 2;
    case launch_exit_check_failed:
        return 1;
    default:
        return 0;
    }
}

int32_t exit_code_pick(int32_t stored, int32_t candidate, bool stopping) {
    if (stopping || candidate == launch_exit_ok) {
        return stored;
    }
    return exit_code_rank(candidate) > exit_code_rank(stored) ? candidate : stored;
}

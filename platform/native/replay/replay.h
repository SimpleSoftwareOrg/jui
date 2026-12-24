#ifndef JUI_PLATFORM_NATIVE_REPLAY_REPLAY_H
#define JUI_PLATFORM_NATIVE_REPLAY_REPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/native/driver/driver.h"

enum replay_limits { replay_session_bytes = 1048576 };

typedef enum {
    replay_same = 0,
    replay_unreadable = 1,
    replay_other_build = 2,
    replay_diverged = 3,
    replay_no_snapshot = 4,
    replay_session_refused = 5,
    replay_system_font = 6,
    replay_other_layout = 7,
    replay_after_secret = 8
} ReplayStatus;

typedef struct {
    uint32_t status;
    uint32_t frames;
    uint32_t from_snapshot;
    uint32_t after_secret;
    uint64_t expected;
    uint64_t found;
} ReplayVerdict;

bool replay_start(const PackagesList *list, DriverTheme theme);
ReplayVerdict replay_check(JuiBytes log, JuiBytes session);

#endif

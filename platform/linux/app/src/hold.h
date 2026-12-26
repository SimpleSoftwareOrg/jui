#ifndef JUI_PLATFORM_LINUX_APP_HOLD_H
#define JUI_PLATFORM_LINUX_APP_HOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/atspi/atspi.h"

enum app_hold_step { app_hold_free = 0, app_hold_wait, app_hold_type };

typedef struct {
    uint64_t until;
    uint32_t identity;
    uint32_t length;
    bool typing;
    bool timed_out;
    char text[atspi_request_bytes];
} AppHold;

bool app_hold_take(AppHold *hold, const AtspiRequest *request, const AccessTree *tree, uint64_t now);
enum app_hold_step app_hold_next(AppHold *hold, const AccessTree *tree, bool current, uint64_t now);
void app_hold_typed(AppHold *hold, uint64_t now);

#endif

#ifndef JUI_PLATFORM_LINUX_APP_REACH_H
#define JUI_PLATFORM_LINUX_APP_REACH_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/access/access.h"

enum app_reach { app_reach_ready = 0, app_reach_missing, app_reach_disabled, app_reach_unseen, app_reach_covered, app_reach_inert };

enum app_reach_limits { app_reach_rest_micros = 250000 };

typedef struct {
    bool (*reaches)(uint32_t identity);
    bool (*pressed)(uint32_t identity, int32_t across, int32_t down);
} AppReachAsk;

typedef struct {
    uint64_t since;
    uint32_t identity;
    int32_t left;
    int32_t top;
} AppReachRest;

enum app_reach app_reach_of(const AccessTree *tree, const char *name, const AppReachAsk *ask);
bool app_reach_rested(AppReachRest *rest, const AccessNode *node, enum app_reach reach, uint64_t now);
const char *app_reach_why(enum app_reach reach);

#endif

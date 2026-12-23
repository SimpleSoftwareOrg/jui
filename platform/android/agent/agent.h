#ifndef JUI_PLATFORM_ANDROID_AGENT_AGENT_H
#define JUI_PLATFORM_ANDROID_AGENT_AGENT_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/native/packages/packages.h"

enum agent_limits {
    agent_name_bytes = 92,
    agent_path_bytes = 160,
    agent_request_bytes = 8192,
    agent_reply_bytes = 65536,
    agent_action_bytes = 16384,
    agent_upload_pieces = 3
};

enum agent_happening {
    agent_quiet = 0,
    agent_session_started = 1,
    agent_session_failed = 2,
    agent_fed = 4,
    agent_received = 8,
    agent_posted = 16,
    agent_post_failed = 32,
    agent_error_posted = 64
};

enum agent_failure { agent_failure_none = 0, agent_failure_address = 1, agent_failure_unreachable = 2, agent_failure_reply = 3 };

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} AgentBody;

typedef struct {
    uint32_t sessions;
    uint32_t posts;
    uint32_t fetches;
    uint32_t failures;
    uint32_t failure;
    uint32_t verdict;
    uint32_t status;
    uint32_t answered;
    uint32_t refused;
    uint32_t errors;
    uint32_t dropped;
    uint32_t catalogs;
    uint32_t faults;
} AgentReport;

bool agent_open(const PackagesList *list, const char *screen, const char *server);
uint32_t agent_step(void);
uint64_t agent_next_at(void);
void agent_wait(uint64_t until);
void agent_wake(void);
bool agent_busy(void);
bool agent_fetch(const char *path, AgentBody *body);
const uint8_t *agent_records_open(uint32_t *length);
void agent_records_close(uint32_t used);
uint32_t agent_send(const uint8_t *bytes, uint32_t length);
bool agent_upload(const AgentBody *pieces, uint32_t count);
AgentReport agent_report(void);
const char *agent_path(void);

#endif

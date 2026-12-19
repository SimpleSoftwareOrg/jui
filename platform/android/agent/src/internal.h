#ifndef JUI_PLATFORM_ANDROID_AGENT_SRC_INTERNAL_H
#define JUI_PLATFORM_ANDROID_AGENT_SRC_INTERNAL_H

#include "platform/android/agent/agent.h"

struct agent_call {
    char server[agent_name_bytes];
    uint32_t request_length;
    uint8_t request[agent_request_bytes];
    uint8_t reply[agent_reply_bytes];
};

bool agent_call_format(struct agent_call *call, uint32_t method, const char *path, const AgentBody *body);
bool agent_call_run(struct agent_call *call, AgentBody *body, AgentReport *report);

#endif

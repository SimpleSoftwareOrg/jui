#include "internal.h"
#include "platform/android/agent/agent.h"
#include "platform/native/driver/driver.h"

static void upload_ring(const JuiReplay *ring) {
    uint32_t first = ring->used < jui_replay_ring_bytes - ring->start ? ring->used : jui_replay_ring_bytes - ring->start;
    AgentBody pieces[agent_upload_pieces] = {
        {(const uint8_t *)&ring->header, sizeof ring->header}, {ring->ring + ring->start, first}, {ring->ring, ring->used - first}};
    bool sent = agent_upload(pieces, agent_upload_pieces);
    android_note("replay ring uploaded at the session's end, bytes and status", (uint32_t)sizeof ring->header + ring->used, sent ? 1u : 0u);
}

void android_agent_upload(const char *screen) {
    const JuiReplay *ring = driver_replay();
    if (ring != NULL && screen[0] != 0 && android_property_on("debug.jui.replay")) {
        upload_ring(ring);
    }
}

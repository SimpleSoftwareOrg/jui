#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/prctl.h>

#include "internal.h"
#include "platform/android/agent/agent.h"
#include "platform/native/driver/driver.h"

static const char *const screen_property = "debug.jui.screen";
static const char *const screen_default = "gallery";
static const char *const server_property = "debug.jui.server";
static const char *const replay_property = "debug.jui.replay";
static const char *const server_default = "10.0.2.2:8040";

struct agent_thread_state {
    pthread_t thread;
    atomic_bool stop;
    atomic_bool shown;
    bool running;
    char screen[android_property_bytes];
    char server[android_property_bytes];
};

static struct agent_thread_state worker;

static bool plain_name(const char *name) {
    for (const char *cursor = name; *cursor != 0; cursor++) {
        bool lower = *cursor >= 'a' && *cursor <= 'z';
        bool digit = *cursor >= '0' && *cursor <= '9';
        if (!lower && !digit && *cursor != '_') {
            return false;
        }
    }
    return name[0] != 0;
}

static void choose(bool session) {
    bool named = android_property_text(screen_property, worker.screen, sizeof worker.screen) && plain_name(worker.screen);
    if (!named) {
        memcpy(worker.screen, screen_default, strlen(screen_default) + 1);
    }
    if (!session) {
        worker.screen[0] = 0;
    }
    if (!android_property_text(server_property, worker.server, sizeof worker.server)) {
        memcpy(worker.server, server_default, strlen(server_default) + 1);
    }
}

static void tell_session(uint32_t happened, const AgentReport *report) {
    const char *path = agent_path();
    if ((happened & agent_session_started) != 0) {
        android_note_text("agent session started", (const uint8_t *)path, (uint32_t)strlen(path), report->sessions);
    }
    if ((happened & agent_session_failed) != 0) {
        android_note_text("agent session failed, retrying", (const uint8_t *)worker.server, (uint32_t)strlen(worker.server), report->failure);
    }
}

static void tell(uint32_t happened) {
    if (happened == agent_quiet) {
        return;
    }
    AgentReport report = agent_report();
    tell_session(happened, &report);
    if ((happened & agent_posted) != 0) {
        android_note((happened & agent_error_posted) != 0 ? "error sent to the agent, answer bytes" : "action sent to the agent, answer bytes",
                     report.answered, report.posts);
    }
    if ((happened & agent_post_failed) != 0) {
        android_note("agent post failed, reason and status", report.failure, report.status);
    }
    if ((happened & (agent_fed | agent_received)) != 0) {
        android_thread_wake();
    }
}

static void rest(void) {
    uint64_t session = agent_next_at();
    uint64_t fonts = agent_busy() ? UINT64_MAX : android_fonts_next_at();
    bool shown = atomic_load_explicit(&worker.shown, memory_order_acquire);
    uint64_t next = session < fonts ? session : fonts;
    agent_wait(shown ? next : UINT64_MAX);
}

static void *agent_main(void *unused) {
    (void)unused;
    (void)prctl(PR_SET_NAME, "jui-agent");
    while (!atomic_load_explicit(&worker.stop, memory_order_acquire)) {
        uint32_t happened = agent_step();
        tell(happened);
        bool loaded = !agent_busy() && android_fonts_step();
        if (happened == agent_quiet && !loaded) {
            rest();
        }
    }
    AgentReport report = agent_report();
    android_note("agent thread done, protocol errors and refused", report.errors, report.refused);
    return NULL;
}

bool android_agent_start(bool session) {
    choose(session);
    bool opened = agent_open(&packages_of_app, worker.screen, worker.server);
    android_note("catalogs linked into this app", agent_report().catalogs, packages_of_app.count);
    if (driver_replay() == NULL && android_property_on(replay_property)) {
        android_note("debug.jui.replay is set, but this build has no recorder; install jui_recording_apk", 0, 0);
    }
    atomic_store_explicit(&worker.stop, false, memory_order_release);
    worker.running = pthread_create(&worker.thread, NULL, agent_main, NULL) == 0;
    return opened && worker.running;
}

void android_agent_show(bool shown) {
    atomic_store_explicit(&worker.shown, shown, memory_order_release);
    agent_wake();
}

static void upload_ring(const JuiReplay *ring) {
    uint32_t first = ring->used < jui_replay_ring_bytes - ring->start ? ring->used : jui_replay_ring_bytes - ring->start;
    AgentBody pieces[agent_upload_pieces] = {
        {(const uint8_t *)&ring->header, sizeof ring->header}, {ring->ring + ring->start, first}, {ring->ring, ring->used - first}};
    bool sent = agent_upload(pieces, agent_upload_pieces);
    android_note("replay ring uploaded at the session's end, bytes and status", (uint32_t)sizeof ring->header + ring->used, sent ? 1u : 0u);
}

void android_agent_stop(void) {
    atomic_store_explicit(&worker.stop, true, memory_order_release);
    agent_wake();
    if (worker.running && pthread_join(worker.thread, NULL) != 0) {
        android_note("agent thread join failed", 0, 0);
    }
    const JuiReplay *ring = driver_replay();
    if (ring != NULL && worker.running && worker.screen[0] != 0 && android_property_on(replay_property)) {
        upload_ring(ring);
    }
    worker.running = false;
}

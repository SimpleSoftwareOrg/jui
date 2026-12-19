#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>

#include "internal.h"
#include "platform/android/fetch/fetch.h"
#include "platform/android/link/link.h"
#include "platform/android/packages/packages.h"

enum agent_constants {
    agent_records_ring_bytes = 65536,
    agent_actions_ring_bytes = 32768,
    agent_action_bytes = 16384,
    agent_path_bytes = 160,
    agent_idle_nanoseconds = 4000000,
    agent_retry_rounds = 500
};

static const char *const screen_property = "debug.jui.screen";
static const char *const screen_default = "gallery";
static const char error_marker[] = "\"error\":";

struct agent_state {
    Protocol protocol;
    PackagesProtocol linked;
    RecordsRing records_out;
    RecordsRing actions_in;
    struct android_call call;
    struct android_body feeding;
    pthread_t thread;
    atomic_bool stop;
    bool running;
    bool started;
    uint32_t idle;
    uint32_t actions_used;
    char screen[android_property_bytes];
    char path[agent_path_bytes];
    _Alignas(records_align) uint8_t records_bytes[agent_records_ring_bytes];
    _Alignas(records_align) uint8_t actions_bytes[agent_actions_ring_bytes];
    _Alignas(records_align) uint8_t actions[agent_action_bytes];
};

static struct agent_state agent;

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

static void choose_screen(void) {
    bool named = android_property_text(screen_property, agent.screen, sizeof agent.screen) && plain_name(agent.screen);
    if (!named) {
        memcpy(agent.screen, screen_default, strlen(screen_default) + 1);
    }
}

static bool make_path(const char *head, const char *tail) {
    size_t first = strlen(head);
    size_t second = strlen(tail);
    size_t screen = strlen(agent.screen);
    if (first + screen + second + 1 > sizeof agent.path) {
        return false;
    }
    memcpy(agent.path, head, first);
    memcpy(agent.path + first, agent.screen, screen);
    memcpy(agent.path + first + screen, tail, second + 1);
    return true;
}

static void begin_session(void) {
    if (agent.idle > 0) {
        agent.idle--;
        return;
    }
    agent.feeding = (struct android_body){NULL, 0};
    agent.started = make_path("/", ".jsonl") && android_exchange(&agent.call, fetch_get, agent.path, &agent.feeding);
    agent.idle = agent.started ? 0u : (uint32_t)agent_retry_rounds;
    android_note_text(agent.started ? "agent session started" : "agent session failed, retrying", (const uint8_t *)agent.path,
                      (uint32_t)strlen(agent.path), agent.feeding.length);
}

static uint32_t fitting_records(const uint8_t *bytes, uint32_t length, uint32_t room) {
    uint32_t place = 0;
    uint32_t size = records_check(bytes, length);
    while (size > 0 && place + size <= room) {
        place += size;
        size = records_check(bytes + place, length - place);
    }
    return place;
}

static bool send_records(void) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(&agent.protocol, &length);
    uint32_t batch = fitting_records(bytes, length, records_ring_writable(&agent.records_out));
    if (batch == 0 || !records_ring_write(&agent.records_out, bytes, batch)) {
        return false;
    }
    protocol_records_drained(&agent.protocol, batch);
    android_thread_wake();
    return true;
}

static bool feed(void) {
    if (agent.feeding.length == 0) {
        return false;
    }
    uint32_t used = protocol_feed(&agent.protocol, agent.feeding.bytes, agent.feeding.length);
    agent.feeding.bytes += used;
    agent.feeding.length -= used;
    return used > 0;
}

static void skip_unreadable(uint32_t got) {
    uint32_t waiting = records_ring_readable(&agent.actions_in);
    if (got == 0 && agent.actions_used == 0 && waiting >= agent_action_bytes) {
        uint32_t dropped = records_ring_read_bytes(&agent.actions_in, agent.actions, agent_action_bytes);
        android_note("oversized action record dropped, bytes", dropped, waiting);
    }
}

static bool take_actions(void) {
    uint32_t room = agent_action_bytes - agent.actions_used;
    uint32_t got = records_ring_read(&agent.actions_in, agent.actions + agent.actions_used, room);
    skip_unreadable(got);
    uint32_t unwrapped = link_unwrap_all(agent.actions + agent.actions_used, got);
    agent.actions_used += got;
    uint32_t refused = agent.protocol.refused;
    uint32_t taken = protocol_receive(&agent.protocol, agent.actions, agent.actions_used);
    memmove(agent.actions, agent.actions + taken, agent.actions_used - taken);
    agent.actions_used -= taken;
    if (agent.protocol.refused != refused) {
        android_note("records refused by the protocol, unwrapped events", agent.protocol.refused - refused, unwrapped);
    }
    return got > 0 || taken > 0;
}

static bool marked(const uint8_t *line, uint32_t length) {
    uint32_t size = sizeof error_marker - 1;
    for (uint32_t i = 0; size <= length && i <= length - size; i++) {
        if (memcmp(line + i, error_marker, size) == 0) {
            return true;
        }
    }
    return false;
}

static void post_line(const uint8_t *line, uint32_t length) {
    bool error = marked(line, length);
    android_note_text(error ? "error sent to the agent" : "action sent to the agent", line, length - 1u, length);
    agent.feeding = (struct android_body){line, length};
    if (!make_path("/", "/actions") || !android_exchange(&agent.call, fetch_post, agent.path, &agent.feeding)) {
        agent.feeding = (struct android_body){NULL, 0};
        android_note("agent post failed, bytes", length, 0);
        return;
    }
    android_note("agent answered, bytes", agent.feeding.length, 0);
}

static bool post_json(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&agent.protocol, &length);
    const uint8_t *end = length > 0 ? memchr(json, '\n', length) : NULL;
    if (agent.feeding.length > 0 || end == NULL) {
        return false;
    }
    uint32_t line = (uint32_t)(end - json) + 1u;
    post_line(json, line);
    protocol_json_drained(&agent.protocol, line);
    return true;
}

static bool step(void) {
    if (!agent.started) {
        begin_session();
        return false;
    }
    bool sent = send_records();
    bool fed = feed();
    bool acted = take_actions();
    bool posted = post_json();
    return sent || fed || acted || posted;
}

static void *agent_main(void *unused) {
    (void)unused;
    struct timespec pause = {0, agent_idle_nanoseconds};
    while (!atomic_load_explicit(&agent.stop, memory_order_acquire)) {
        if (!step() && nanosleep(&pause, NULL) != 0) {
            android_note("agent sleep interrupted", 0, 0);
        }
    }
    android_note("agent thread done", agent.protocol.errors, agent.protocol.refused);
    return NULL;
}

static bool open_link(void) {
    bool rings = records_ring_init(&agent.records_out, agent.records_bytes, agent_records_ring_bytes) &&
                 records_ring_init(&agent.actions_in, agent.actions_bytes, agent_actions_ring_bytes);
    bool linked = packages_protocol(&packages_of_app, &agent.linked);
    protocol_open(&agent.protocol, &agent.linked.config);
    android_note("catalogs linked into this app", agent.linked.config.catalog_count, packages_of_app.count);
    return rings && linked;
}

bool android_agent_start(void) {
    choose_screen();
    agent.started = false;
    agent.idle = 0;
    agent.actions_used = 0;
    agent.feeding = (struct android_body){NULL, 0};
    atomic_store_explicit(&agent.stop, false, memory_order_release);
    agent.running = open_link() && pthread_create(&agent.thread, NULL, agent_main, NULL) == 0;
    return agent.running;
}

void android_agent_stop(void) {
    atomic_store_explicit(&agent.stop, true, memory_order_release);
    if (agent.running && pthread_join(agent.thread, NULL) != 0) {
        android_note("agent thread join failed", 0, 0);
    }
    agent.running = false;
}

RecordsRing *android_agent_records(void) {
    return &agent.records_out;
}

RecordsRing *android_agent_actions(void) {
    return &agent.actions_in;
}

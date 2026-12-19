#include <pthread.h>
#include <string.h>

#include "platform/android/agent/src/internal.h"
#include "platform/android/fetch/fetch.h"

enum agent_constants { agent_retry_rounds = 500 };

static const char error_marker[] = "\"error\":";

struct agent_state {
    pthread_mutex_t lock;
    Protocol protocol;
    PackagesProtocol linked;
    struct agent_call call;
    AgentBody feeding;
    AgentReport report;
    bool session;
    bool started;
    uint32_t idle;
    uint32_t actions_used;
    char screen[agent_name_bytes];
    char path[agent_path_bytes];
    _Alignas(records_align) uint8_t actions[agent_action_bytes];
};

static struct agent_state agent = {.lock = PTHREAD_MUTEX_INITIALIZER};

static void lock(void) {
    if (pthread_mutex_lock(&agent.lock) != 0) {
        agent.report.faults++;
    }
}

static void unlock(void) {
    if (pthread_mutex_unlock(&agent.lock) != 0) {
        agent.report.faults++;
    }
}

static bool copy_name(char *target, const char *source) {
    size_t length = source != NULL ? strlen(source) : 0;
    if (length >= agent_name_bytes) {
        return false;
    }
    memcpy(target, source != NULL ? source : "", length);
    target[length] = 0;
    return true;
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

bool agent_open(const PackagesList *list, const char *screen, const char *server) {
    lock();
    bool named = copy_name(agent.screen, screen) && copy_name(agent.call.server, server);
    bool linked = packages_protocol(list, &agent.linked);
    protocol_open(&agent.protocol, &agent.linked.config);
    agent.report = (AgentReport){.catalogs = agent.linked.config.catalog_count};
    agent.feeding = (AgentBody){NULL, 0};
    agent.session = named && agent.screen[0] != 0;
    agent.started = false;
    agent.idle = 0;
    agent.actions_used = 0;
    agent.path[0] = 0;
    unlock();
    return named && linked;
}

static uint32_t begin_session(void) {
    if (agent.idle > 0) {
        agent.idle--;
        return agent_quiet;
    }
    AgentBody none = {NULL, 0};
    agent.started = make_path("/", ".jsonl") && agent_call_format(&agent.call, fetch_get, agent.path, &none) &&
                    agent_call_run(&agent.call, &agent.feeding, &agent.report);
    agent.idle = agent.started ? 0u : (uint32_t)agent_retry_rounds;
    agent.report.sessions += agent.started ? 1u : 0u;
    return agent.started ? agent_session_started : agent_session_failed;
}

static uint32_t feed(void) {
    if (agent.feeding.length == 0) {
        return agent_quiet;
    }
    lock();
    uint32_t used = protocol_feed(&agent.protocol, agent.feeding.bytes, agent.feeding.length);
    unlock();
    agent.feeding.bytes += used;
    agent.feeding.length -= used;
    return used > 0 ? agent_fed : agent_quiet;
}

static uint32_t receive(void) {
    uint32_t refused = agent.protocol.refused;
    uint32_t taken = protocol_receive(&agent.protocol, agent.actions, agent.actions_used);
    memmove(agent.actions, agent.actions + taken, agent.actions_used - taken);
    agent.actions_used -= taken;
    agent.report.refused += agent.protocol.refused - refused;
    agent.report.errors = agent.protocol.errors;
    return taken > 0 ? agent_received : agent_quiet;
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

static uint32_t take_line(void) {
    uint32_t length = 0;
    const uint8_t *json = protocol_json(&agent.protocol, &length);
    const uint8_t *end = length > 0 ? memchr(json, '\n', length) : NULL;
    if (end == NULL) {
        return agent_quiet;
    }
    uint32_t line = (uint32_t)(end - json) + 1u;
    AgentBody body = {json, line};
    bool formatted = make_path("/", "/actions") && agent_call_format(&agent.call, fetch_post, agent.path, &body);
    protocol_json_drained(&agent.protocol, line);
    uint32_t error = marked(json, line) ? (uint32_t)agent_error_posted : (uint32_t)agent_quiet;
    return formatted ? agent_posted | error : agent_post_failed;
}

static uint32_t post(void) {
    if (agent.feeding.length > 0) {
        return agent_quiet;
    }
    lock();
    uint32_t happened = receive() | take_line();
    unlock();
    if ((happened & agent_posted) == 0) {
        return happened;
    }
    agent.report.posts++;
    bool answered = agent_call_run(&agent.call, &agent.feeding, &agent.report);
    agent.report.answered = agent.feeding.length;
    return answered ? happened : (happened & ~(uint32_t)agent_posted) | agent_post_failed;
}

uint32_t agent_step(void) {
    if (!agent.session) {
        return agent_quiet;
    }
    if (!agent.started) {
        return begin_session();
    }
    return feed() | post();
}

bool agent_busy(void) {
    return agent.feeding.length > 0;
}

bool agent_fetch(const char *path, AgentBody *body) {
    AgentBody none = {NULL, 0};
    *body = none;
    if (agent.feeding.length > 0 || !agent_call_format(&agent.call, fetch_get, path, &none)) {
        return false;
    }
    agent.report.fetches++;
    return agent_call_run(&agent.call, body, &agent.report);
}

bool agent_upload(const AgentBody *pieces, uint32_t count) {
    AgentBody answer = {NULL, 0};
    bool named = agent.screen[0] != 0 && make_path("/", "/replay");
    bool sent = named && agent_call_upload(&agent.call, agent.path, pieces, count) && agent_call_run(&agent.call, &answer, &agent.report);
    agent.call.upload_count = 0;
    return sent;
}

const uint8_t *agent_records_open(uint32_t *length) {
    lock();
    return protocol_records(&agent.protocol, length);
}

void agent_records_close(uint32_t used) {
    if (used > 0) {
        protocol_records_drained(&agent.protocol, used);
    }
    unlock();
}

static uint32_t fitting(const uint8_t *bytes, uint32_t length, uint32_t room) {
    uint32_t place = 0;
    uint32_t size = records_check(bytes, length);
    while (size > 0 && place + size <= room) {
        place += size;
        size = records_check(bytes + place, length - place);
    }
    return place;
}

static uint32_t oversized(const uint8_t *bytes, uint32_t length) {
    uint32_t size = records_check(bytes, length);
    if (size <= agent_action_bytes) {
        return 0;
    }
    agent.report.dropped++;
    return size;
}

uint32_t agent_send(const uint8_t *bytes, uint32_t length) {
    lock();
    uint32_t taken = fitting(bytes, length, agent_action_bytes - agent.actions_used);
    memcpy(agent.actions + agent.actions_used, bytes, taken);
    agent.actions_used += taken;
    (void)receive();
    uint32_t skipped = taken == 0 && agent.actions_used == 0 ? oversized(bytes, length) : 0u;
    unlock();
    return taken + skipped;
}

AgentReport agent_report(void) {
    lock();
    AgentReport report = agent.report;
    unlock();
    return report;
}

const char *agent_path(void) {
    return agent.path;
}

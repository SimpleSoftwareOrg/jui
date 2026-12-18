#define _POSIX_C_SOURCE 200809L

#include "protocol/thread/thread.h"

#include <stddef.h>
#include <string.h>
#include <time.h>

bool protocol_thread_open(ProtocolThread *thread, const ProtocolConfig *config) {
    protocol_open(&thread->protocol, config);
    thread->json_used = 0;
    thread->actions_used = 0;
    thread->interruptions = 0;
    return thread->records_out.capacity >= records_cap_record_bytes && thread->json_in.capacity > 0 &&
           thread->actions_in.capacity > 0 && thread->json_out.capacity > 0;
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

static bool send_records(ProtocolThread *thread) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(&thread->protocol, &length);
    uint32_t batch = fitting_records(bytes, length, records_ring_writable(&thread->records_out));
    if (batch == 0 || !records_ring_write(&thread->records_out, bytes, batch)) {
        return false;
    }
    protocol_records_drained(&thread->protocol, batch);
    return true;
}

static bool send_json(ProtocolThread *thread) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_json(&thread->protocol, &length);
    uint32_t room = records_ring_writable(&thread->json_out);
    uint32_t batch = length < room ? length : room;
    if (batch == 0 || !records_ring_write(&thread->json_out, bytes, batch)) {
        return false;
    }
    protocol_json_drained(&thread->protocol, batch);
    return true;
}

static bool take_actions(ProtocolThread *thread) {
    uint32_t room = protocol_thread_action_bytes - thread->actions_used;
    uint32_t got = records_ring_read(&thread->actions_in, thread->actions + thread->actions_used, room);
    thread->actions_used += got;
    uint32_t taken = protocol_receive(&thread->protocol, thread->actions, thread->actions_used);
    memmove(thread->actions, thread->actions + taken, thread->actions_used - taken);
    thread->actions_used -= taken;
    return got > 0 || taken > 0;
}

static bool take_json(ProtocolThread *thread) {
    uint32_t room = protocol_thread_json_bytes - thread->json_used;
    uint32_t got = records_ring_read_bytes(&thread->json_in, thread->json + thread->json_used, room);
    thread->json_used += got;
    uint32_t fed = protocol_feed(&thread->protocol, thread->json, thread->json_used);
    memmove(thread->json, thread->json + fed, thread->json_used - fed);
    thread->json_used -= fed;
    return got > 0 || fed > 0;
}

bool protocol_thread_step(ProtocolThread *thread) {
    bool sent = send_records(thread);
    bool answered = send_json(thread);
    bool acted = take_actions(thread);
    bool fed = take_json(thread);
    return sent || answered || acted || fed;
}

void protocol_thread_run(ProtocolThread *thread, const _Atomic bool *stop) {
    struct timespec pause = {0, protocol_thread_idle_nanoseconds};
    while (!atomic_load_explicit(stop, memory_order_acquire)) {
        if (!protocol_thread_step(thread) && nanosleep(&pause, NULL) != 0) {
            thread->interruptions++;
        }
    }
}

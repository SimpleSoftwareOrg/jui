#ifndef JUI_PROTOCOL_THREAD_THREAD_H
#define JUI_PROTOCOL_THREAD_THREAD_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "protocol/protocol.h"
#include "records/records.h"
#include "records/ring/ring.h"

enum {
    protocol_thread_json_bytes = 16384,
    protocol_thread_action_bytes = records_cap_record_bytes,
    protocol_thread_idle_nanoseconds = 200000
};

typedef struct {
    RecordsRing json_in;
    RecordsRing records_out;
    RecordsRing actions_in;
    RecordsRing json_out;
    Protocol protocol;
    uint32_t json_used;
    uint32_t actions_used;
    uint32_t interruptions;
    uint8_t json[protocol_thread_json_bytes];
    _Alignas(records_align) uint8_t actions[protocol_thread_action_bytes];
} ProtocolThread;

__attribute__((warn_unused_result)) bool protocol_thread_open(ProtocolThread *thread, const ProtocolConfig *config);
__attribute__((warn_unused_result)) bool protocol_thread_step(ProtocolThread *thread);
void protocol_thread_run(ProtocolThread *thread, const _Atomic bool *stop);

#endif

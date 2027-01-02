#include <stddef.h>
#include <string.h>

#include "conformance/tests/runner/route.h"
#include "rt/conv.h"

enum { settle_words = 512 };

static uint64_t settle_space[settle_words];
static uint8_t null_program[records_program_header_bytes + records_size_op];
static RecordsProgramWriter null_writer;

static VText called_name(const RecordsAgentCall *call) {
    VText none = {NULL, 0};
    const uint8_t *program = records_span_bytes(&call->header, call->program);
    RecordsProgram head = {0, 0};
    RecordsOp last;
    if (call->program.length < sizeof head) {
        return none;
    }
    memcpy(&head, program, sizeof head);
    if (head.op_count == 0 || !records_program_op(program, call->program.length, head.op_count - 1, &last) || last.code != records_op_call) {
        return none;
    }
    VText name = {program + last.offset, last.length};
    return records_program_check(program, call->program.length, false) ? name : none;
}

static const ConformanceRouteDouble *double_of(const RecordsAgentCall *call) {
    VText name = called_name(call);
    for (uint32_t i = 0; name.length > 0 && i < route_state.route->double_count; i++) {
        if (vtree_same_text(name, vtree_cstring(route_state.route->doubles[i].name))) {
            return &route_state.route->doubles[i];
        }
    }
    return NULL;
}

static uint32_t code_of(const char *name) {
    for (uint32_t i = 1; name != NULL && i < records_code_count; i++) {
        if (strcmp(records_code_names[i], name) == 0) {
            return i;
        }
    }
    return name != NULL ? records_code_execution_error : 0;
}

static void settle(const RecordsAgentCall *call, const ConformanceRouteDouble *held) {
    RecordsWriter writer;
    records_program_reset(&null_writer);
    records_program_emit(&null_writer, records_op_null, 0, 0);
    uint32_t length = records_program_finish(&null_writer, null_program, sizeof null_program);
    records_writer_open(&writer, (uint8_t *)settle_space, sizeof settle_space, 1);
    RecordsFunctionResult *result = records_writer_start(&writer, records_kind_function_result, 0);
    if (result == NULL) {
        route_state.overflow = true;
        return;
    }
    result->code = code_of(held->code);
    result->call_id = records_writer_tail(&writer, records_span_bytes(&call->header, call->call_id), call->call_id.length);
    result->value = records_writer_tail(&writer, null_program, held->code == NULL ? length : 0);
    result->message = records_writer_tail(&writer, held->message, held->message != NULL ? conv_at_most_u32(strlen(held->message)) : 0);
    route_state.overflow = records_writer_finish(&writer) == 0 || route_state.overflow;
    const void *settled = settle_space;
    route_state.moved = jui_eval_route_settle(&route_state.routing, settled) || route_state.moved;
}

static bool taken(const void *record) {
    const RecordsAgentCall *call = record;
    const ConformanceRouteDouble *held = call->header.kind == records_kind_agent_call ? double_of(call) : NULL;
    if (held == NULL) {
        return false;
    }
    if (held->effect != NULL) {
        route_feed(held->effect);
    }
    settle(call, held);
    return true;
}

uint32_t route_doubles_take(uint8_t *records, uint32_t used) {
    uint32_t kept = 0;
    for (uint32_t place = 0; place < used;) {
        uint32_t size = records_check(records + place, used - place);
        if (size == 0) {
            break;
        }
        if (!taken(records + place)) {
            memmove(records + kept, records + place, size);
            kept += size;
        }
        place += size;
    }
    return kept;
}

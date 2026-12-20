#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { seen_bits = 64, answer_records = 2 };

typedef struct {
    RecordsAgentCall call;
    ProtocolText call_id;
    ProtocolText name;
    uint32_t catalog;
    RecordsOp head;
    ConstantTree tree;
} AgentRequest;

typedef struct {
    uint32_t code;
    const char *reason;
    const char *prefix;
    const char *middle;
} AgentRefusal;

uint32_t calls_find(const Protocol *protocol, const ProtocolText *ident) {
    const ProtocolCalls *calls = &protocol->calls;
    for (uint32_t entry = 0; entry < protocol_pending_call_cap; entry++) {
        bool same = calls->id_lengths[entry] == ident->length && memcmp(calls->ids[entry], ident->bytes, ident->length) == 0;
        if (calls->id_lengths[entry] > 0 && same) {
            return entry;
        }
    }
    return RECORDS_NONE;
}

void calls_release(Protocol *protocol, uint32_t entry) {
    if (entry < protocol_pending_call_cap && protocol->calls.id_lengths[entry] > 0) {
        protocol->calls.id_lengths[entry] = 0;
        protocol->calls.used--;
    }
}

void calls_drop_surface(Protocol *protocol, uint32_t surface) {
    for (uint32_t entry = 0; entry < protocol_pending_call_cap; entry++) {
        if (protocol->calls.surface[entry] == surface) {
            calls_release(protocol, entry);
        }
    }
}

static void calls_keep(Protocol *protocol, const AgentRequest *request) {
    ProtocolCalls *calls = &protocol->calls;
    for (uint32_t entry = 0; entry < protocol_pending_call_cap; entry++) {
        if (calls->id_lengths[entry] == 0) {
            calls->surface[entry] = request->call.surface;
            calls->cause[entry] = request->call.header.sequence;
            calls->id_lengths[entry] = request->call_id.length;
            memcpy(calls->ids[entry], request->call_id.bytes, request->call_id.length);
            calls->used++;
            return;
        }
    }
}

static bool request_read(Protocol *protocol, const uint8_t *record, AgentRequest *request) {
    memcpy(&request->call, record, sizeof request->call);
    request->call_id.bytes = record + request->call.call_id.offset;
    request->call_id.length = request->call.call_id.length;
    if (request->call_id.length == 0 || request->call_id.length > protocol_id_cap) {
        return false;
    }
    ProtocolText program = {record + request->call.program.offset, request->call.program.length};
    if (!constant_call(protocol, program, &request->tree, &request->head)) {
        return false;
    }
    request->name.bytes = program.bytes + request->head.offset;
    request->name.length = request->head.length;
    return true;
}

static AgentRefusal refusal(uint32_t code, const char *reason) {
    AgentRefusal made = {code, reason, NULL, NULL};
    return made;
}

typedef struct {
    const ProtocolCatalog *catalog;
    const CatalogFunction *entry;
    const ConstantTree *tree;
    uint64_t seen;
} ArgumentScope;

static AgentRefusal check_member(ArgumentScope *scope, uint32_t key) {
    const ConstantTree *tree = scope->tree;
    ProtocolText name = constant_text(tree, key);
    uint32_t value = tree->next[key];
    ProtocolText literal = {NULL, 0};
    literal = tree->ops[value].code == records_op_string ? constant_text(tree, value) : literal;
    uint32_t index = catalog_member(scope->catalog, scope->entry->first, scope->entry->count, &name);
    if (index == RECORDS_NONE) {
        bool closed = (scope->entry->flags & catalog_function_closed) != 0;
        return refusal(closed ? records_code_expression_error : 0, "Unknown argument for the function");
    }
    scope->seen |= index < seen_bits ? (uint64_t)1 << index : 0;
    const CatalogProperty *argument = &scope->catalog->properties[scope->entry->first + index];
    bool fits = kind_takes(scope->catalog, argument, shape_of_op(tree->ops[value].code), &literal);
    return refusal(fits ? 0 : records_code_expression_error, "Argument does not match the function's schema");
}

static AgentRefusal check_required(const ArgumentScope *scope) {
    for (uint32_t i = 0; i < scope->entry->count && i < seen_bits; i++) {
        bool required = (scope->catalog->properties[scope->entry->first + i].flags & catalog_property_required) != 0;
        if (required && ((scope->seen >> i) & 1) == 0) {
            return refusal(records_code_expression_error, "Function call is missing a required argument");
        }
    }
    return refusal(0, NULL);
}

static AgentRefusal check_arguments(const ProtocolCatalog *catalog, const CatalogFunction *entry, const ConstantTree *tree) {
    ArgumentScope scope = {catalog, entry, tree, 0};
    for (uint32_t key = tree->first[tree->count - 1]; key != tree_none; key = tree->next[tree->next[key]]) {
        AgentRefusal found = check_member(&scope, key);
        if (found.code != 0) {
            return found;
        }
    }
    return check_required(&scope);
}

static AgentRefusal named(AgentRefusal found, const char *prefix, const char *middle) {
    found.prefix = prefix;
    found.middle = middle;
    found.reason = found.reason == NULL ? "" : found.reason;
    return found;
}

static AgentRefusal check_function(const Protocol *protocol, const AgentRequest *request) {
    const ProtocolCatalog *catalog = catalog_table(protocol, request->catalog);
    uint32_t index = catalog == NULL ? RECORDS_NONE : catalog_function(catalog, &request->name);
    if (index == RECORDS_NONE) {
        return refusal(0, NULL);
    }
    const CatalogFunction *entry = &catalog->functions[index];
    AgentRefusal found = refusal(records_code_expression_error, NULL);
    if ((entry->flags & catalog_function_renderer) == 0) {
        return named(found, "Function '", "' is agentOnly and cannot be called by the renderer");
    }
    if ((entry->flags & catalog_function_activation) != 0 && (request->call.flags & records_agent_activated) == 0) {
        return named(found, "Function '", "' requires user activation");
    }
    found = check_arguments(catalog, entry, &request->tree);
    return found.code == 0 ? found : named(found, "Validation failed for function '", "': ");
}

static AgentRefusal check_catalog(const Protocol *protocol, AgentRequest *request) {
    bool chosen = request->head.count != RECORDS_NO_CATALOG;
    uint32_t slot = chosen ? request->head.count : protocol->surfaces.catalog[request->call.surface];
    bool named = slot < protocol->catalogs.count && catalog_name(protocol, slot).length > 0;
    if (!named || (protocol->catalogs.configured_count > 0 && !catalog_usable(protocol, slot))) {
        return refusal(records_code_catalog_error, named || chosen ? "Catalog not found" : "Surface has no default catalogId");
    }
    request->catalog = slot;
    return check_function(protocol, request);
}

static AgentRefusal check_request(const Protocol *protocol, AgentRequest *request) {
    if (!protocol->surfaces.active[request->call.surface]) {
        return refusal(records_code_expression_error, "Surface is not active");
    }
    if (request->name.length == 0 || request->name.bytes[0] == '@') {
        return refusal(records_code_expression_error, "System functions are not routed to the agent");
    }
    AgentRefusal found = check_catalog(protocol, request);
    if (found.code != 0) {
        return found;
    }
    if (calls_find(protocol, &request->call_id) != RECORDS_NONE) {
        return refusal(records_code_expression_error, "functionCallId is already pending");
    }
    const ProtocolLimit *limit = &protocol_limits[protocol_limit_pending_calls];
    return refusal(protocol->calls.used >= limit->value ? limit->code : 0, limit->message);
}

static RecordsSpan refusal_text(ProtocolOutbox *outbox, const AgentRequest *request, const AgentRefusal *found) {
    if (found->prefix == NULL) {
        return outbox_tail(outbox, found->reason, text_size(found->reason));
    }
    uint32_t offset = outbox_align(outbox);
    bool written = outbox_append(outbox, found->prefix, text_size(found->prefix)) &&
                   outbox_append(outbox, request->name.bytes, request->name.length) &&
                   outbox_append(outbox, found->middle, text_size(found->middle)) &&
                   outbox_append(outbox, found->reason, text_size(found->reason));
    RecordsSpan empty = {0, 0};
    return written ? outbox_span(outbox, offset) : empty;
}

static bool write_refusal(Protocol *protocol, const AgentRequest *request, const AgentRefusal *found) {
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsFunctionResult *result = outbox_start(outbox, records_kind_function_result);
    if (result == NULL) {
        return false;
    }
    result->header.sequence = outbox->sequence;
    result->header.cause = request->call.header.sequence;
    result->code = found->code;
    result->call_id = outbox_tail(outbox, request->call_id.bytes, request->call_id.length);
    result->message = refusal_text(outbox, request, found);
    return outbox_finish(outbox);
}

static bool write_answer_commit(ProtocolOutbox *outbox) {
    RecordsCommit *record = outbox_start(outbox, records_kind_commit);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = outbox->sequence + 1;
    record->message = outbox->messages;
    return outbox_finish(outbox);
}

static uint32_t refuse(Protocol *protocol, const AgentRequest *request, const AgentRefusal *found) {
    ProtocolOutbox *outbox = &protocol->outbox;
    if (protocol->message.active || outbox->used != outbox->committed || !outbox_room_for_message(outbox)) {
        return receive_wait;
    }
    outbox_begin_message(outbox);
    if (!write_refusal(protocol, request, found) || !write_answer_commit(outbox)) {
        outbox_rewind(outbox, outbox->committed);
        return receive_wait;
    }
    outbox->sequence += answer_records;
    outbox->messages++;
    outbox_commit(outbox);
    return receive_ok;
}

static void write_request(ProtocolWriter *writer, const Protocol *protocol, const AgentRequest *request) {
    ProtocolText surface = surface_id(protocol, request->call.surface);
    ProtocolText catalog = catalog_name(protocol, request->catalog);
    writer_text(writer, "{\"version\":\"1.0\",\"callAgentFunction\":{\"surfaceId\":");
    writer_string(writer, surface.bytes, surface.length);
    writer_member(writer, "functionCallId", false);
    writer_string(writer, request->call_id.bytes, request->call_id.length);
    writer_text(writer, ",\"callFunction\":{\"@call\":");
    writer_string(writer, request->name.bytes, request->name.length);
    writer_member(writer, "catalogId", false);
    writer_string(writer, catalog.bytes, catalog.length);
    writer_member(writer, "args", false);
    const ProtocolCatalog *table = catalog_table(protocol, request->catalog);
    uint32_t index = table == NULL ? RECORDS_NONE : catalog_function(table, &request->name);
    defaults_write(writer, table, index == RECORDS_NONE ? NULL : &table->functions[index], &request->tree);
    writer_text(writer, "}}}");
}

static uint32_t send_request(Protocol *protocol, const AgentRequest *request) {
    ProtocolWriter writer = json_writer(protocol);
    line_open(&writer, protocol);
    write_request(&writer, protocol, request);
    line_close(&writer, protocol);
    json_commit(protocol, &writer);
    if (!writer.failed) {
        calls_keep(protocol, request);
        return receive_ok;
    }
    if (protocol->json.used > protocol->json.drained) {
        return receive_blocked;
    }
    AgentRefusal found = refusal(records_code_expression_error, "callAgentFunction exceeds the JSON outbox");
    return refuse(protocol, request, &found);
}

uint32_t agent_receive(Protocol *protocol, const uint8_t *record) {
    AgentRequest request;
    if (!request_read(protocol, record, &request)) {
        return receive_bad;
    }
    AgentRefusal found = check_request(protocol, &request);
    return found.code != 0 ? refuse(protocol, &request, &found) : send_request(protocol, &request);
}

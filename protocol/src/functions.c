#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { seen_bits = 64 };

typedef struct {
    const ProtocolCatalog *catalog;
    const CatalogFunction *entry;
    uint64_t seen;
} CallScope;

static uint32_t fail_call(Protocol *protocol, uint32_t code, const char *message) {
    call_refuse(protocol);
    return protocol_fail_value(protocol, code, message, NULL);
}

static uint32_t fail_argument(Protocol *protocol, const char *message, const ProtocolText *argument) {
    call_refuse(protocol);
    return protocol_fail_value(protocol, records_code_validation_failed, message, argument);
}

uint32_t function_caller(const Protocol *protocol) {
    return call_requested(protocol) ? catalog_function_agent : catalog_function_renderer;
}

const char *function_boundary(const Protocol *protocol) {
    return call_requested(protocol) ? "rendererOnly function called by the agent" : "agentOnly function called by the renderer";
}

static uint32_t check_member(Protocol *protocol, CallScope *scope, const OpMember *member) {
    const RecordsOp *ops = protocol->scratch;
    ProtocolText key = {protocol->program.pool + ops[member->key].offset, ops[member->key].length};
    ProtocolText literal = {NULL, 0};
    if (ops[member->value].code == records_op_string) {
        literal.bytes = protocol->program.pool + ops[member->value].offset;
        literal.length = ops[member->value].length;
    }
    uint32_t index = catalog_member(scope->catalog, scope->entry->first, scope->entry->count, &key);
    if (index == RECORDS_NONE) {
        bool closed = (scope->entry->flags & catalog_function_closed) != 0;
        return closed ? fail_argument(protocol, "Unknown argument for the function", &key) : 0;
    }
    scope->seen |= index < seen_bits ? (uint64_t)1 << index : 0;
    const CatalogProperty *argument = &scope->catalog->properties[scope->entry->first + index];
    bool fits = kind_takes(scope->catalog, argument, shape_of_op(ops[member->value].code), &literal);
    return fits ? 0 : fail_argument(protocol, "Argument does not match the function's schema", &key);
}

static uint32_t check_required(Protocol *protocol, const CallScope *scope) {
    for (uint32_t i = 0; i < scope->entry->count && i < seen_bits; i++) {
        const CatalogProperty *argument = &scope->catalog->properties[scope->entry->first + i];
        if ((argument->flags & catalog_property_required) != 0 && ((scope->seen >> i) & 1) == 0) {
            ProtocolText name = catalog_text(scope->catalog, argument->name);
            return fail_argument(protocol, "Function call is missing a required argument", &name);
        }
    }
    return 0;
}

static uint32_t check_arguments(Protocol *protocol, CallScope *scope, uint32_t count) {
    const RecordsOp *ops = protocol->scratch;
    uint32_t pairs = count > 0 ? ops[count - 1].count : 0;
    OpMember member = op_member_last(ops, count > 0 ? count - 1 : 0);
    for (uint32_t i = 0; i < pairs; i++) {
        uint32_t code = check_member(protocol, scope, &member);
        if (code != 0) {
            return code;
        }
        member = op_member_previous(ops, &member);
    }
    return check_required(protocol, scope);
}

static uint32_t resolve_in(Protocol *protocol, const ProtocolText *name, uint32_t count, RecordsOp *call) {
    CallScope scope = {catalog_table(protocol, call->count), NULL, 0};
    if ((scope.catalog->flags & catalog_open_functions) != 0) {
        return 0;
    }
    call->index = catalog_function(scope.catalog, name);
    if (call->index == RECORDS_NONE) {
        bool required = protocol->strict || call_at_root(protocol);
        return required ? fail_call(protocol, records_code_validation_failed, "Unrecognized function") : 0;
    }
    scope.entry = &scope.catalog->functions[call->index];
    if ((scope.entry->flags & function_caller(protocol)) == 0) {
        return fail_call(protocol, records_code_validation_failed, function_boundary(protocol));
    }
    return check_arguments(protocol, &scope, count);
}

static uint32_t call_catalog(Protocol *protocol, const RecordsOp *call, uint32_t *slot) {
    bool named = call->count != RECORDS_NO_CATALOG;
    uint32_t chosen = named ? call->count : default_catalog(protocol);
    bool unnamed = !named && chosen != RECORDS_NONE && catalog_name(protocol, chosen).length == 0;
    if ((named && !catalog_usable(protocol, chosen)) || unnamed) {
        return fail_call(protocol, records_code_catalog_not_found, unnamed ? "Surface has no default catalogId" : "Catalog not found");
    }
    *slot = catalog_usable(protocol, chosen) ? chosen : RECORDS_NONE;
    return 0;
}

static uint32_t check_argument_names(Protocol *protocol, uint32_t count) {
    const RecordsOp *ops = protocol->scratch;
    uint32_t pairs = count > 0 ? ops[count - 1].count : 0;
    OpMember member = op_member_last(ops, count > 0 ? count - 1 : 0);
    for (uint32_t i = 0; i < pairs; i++) {
        ProtocolText key = {protocol->program.pool + ops[member.key].offset, ops[member.key].length};
        if (!text_identifier(&key)) {
            return fail_argument(protocol, "Argument name must be a UAX #31 identifier", &key);
        }
        member = op_member_previous(ops, &member);
    }
    return 0;
}

uint32_t function_resolve(Protocol *protocol, const ProtocolText *name, uint32_t count, RecordsOp *call) {
    call->index = RECORDS_NONE;
    if (name->length > 0 && name->bytes[0] == '@') {
        return fail_call(protocol, records_code_validation_failed, "Unknown system function");
    }
    if (!text_identifier(name)) {
        return fail_call(protocol, records_code_validation_failed, "Function name must be a UAX #31 identifier");
    }
    uint32_t named = check_argument_names(protocol, count);
    if (named != 0) {
        return named;
    }
    uint32_t slot = RECORDS_NONE;
    uint32_t code = protocol->catalogs.configured_count == 0 ? 0 : call_catalog(protocol, call, &slot);
    if (code != 0 || slot == RECORDS_NONE) {
        return code;
    }
    call->count = slot;
    return resolve_in(protocol, name, count, call);
}

#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { legacy_count = 3 };

static const char *const legacy_names[legacy_count] = {"metadata", "accessibility", "checks"};
static const char *const envelope_names[legacy_count] = {"@metadata", "@accessibility", "@checks"};

uint32_t default_catalog(const Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    if (message->kind == message_create_surface) {
        return message->catalog_slot;
    }
    if (message->surface < records_cap_surface && protocol->surfaces.active[message->surface]) {
        return protocol->surfaces.catalog[message->surface];
    }
    return RECORDS_NONE;
}

const CatalogType *component_entry(const Protocol *protocol, uint32_t slot, const ProtocolCatalog **catalog) {
    const ProtocolComponent *component = &protocol->message.component;
    *catalog = catalog_usable(protocol, slot) ? catalog_table(protocol, slot) : NULL;
    if (*catalog == NULL || !component->type.present) {
        return NULL;
    }
    ProtocolText type = name_text(&component->type);
    uint32_t index = catalog_type(*catalog, &type);
    return index == RECORDS_NONE ? NULL : &(*catalog)->types[index];
}

static bool bare_declared(const Protocol *protocol, uint32_t slot, const ProtocolText *key) {
    const ProtocolCatalog *catalog = NULL;
    const CatalogType *entry = component_entry(protocol, slot, &catalog);
    return entry != NULL && catalog_member(catalog, entry->first, entry->count, key) != RECORDS_NONE;
}

bool legacy_catalog(const Protocol *protocol, const ProtocolText *key) {
    return text_is(key, "catalogId") && !bare_declared(protocol, default_catalog(protocol), key);
}

uint32_t component_catalog(const Protocol *protocol) {
    uint32_t slot = protocol->message.component.catalog_slot;
    return slot != RECORDS_NONE ? slot : default_catalog(protocol);
}

const char *legacy_envelope(const Protocol *protocol, const ProtocolText *key) {
    for (uint32_t i = 0; i < legacy_count; i++) {
        if (text_is(key, legacy_names[i])) {
            return bare_declared(protocol, component_catalog(protocol), key) ? NULL : envelope_names[i];
        }
    }
    return NULL;
}

static uint32_t extensions_check(Protocol *protocol, const RecordsOp *ops, uint32_t object) {
    OpMember member = op_member_last(ops, object);
    for (uint32_t i = 0; i < ops[object].count; i++) {
        ProtocolText key = op_text(protocol, member.key);
        if (!text_identifier(&key)) {
            return protocol_fail(protocol, records_code_validation_failed, "Extension key must be a UAX #31 identifier");
        }
        member = op_member_previous(ops, &member);
    }
    return 0;
}

static uint32_t metadata_root(const Protocol *protocol) {
    const RecordsProgramWriter *program = &protocol->program;
    bool empty = program->failed || program->op_count == 0;
    return empty || program->ops[program->op_count - 1].code == records_op_null ? RECORDS_NONE : program->op_count - 1;
}

uint32_t metadata_check(Protocol *protocol) {
    const RecordsOp *ops = protocol->program.ops;
    uint32_t root = metadata_root(protocol);
    if (root == RECORDS_NONE || ops[root].code != records_op_object) {
        return root == RECORDS_NONE ? 0 : protocol_fail(protocol, records_code_validation_failed, "metadata must be an object");
    }
    OpMember member = op_member_last(ops, root);
    uint32_t code = 0;
    for (uint32_t i = 0; i < ops[root].count && code == 0; i++) {
        ProtocolText key = op_text(protocol, member.key);
        if (!text_is(&key, "extensions") || ops[member.value].code != records_op_object) {
            return protocol_fail(protocol, records_code_validation_failed, "metadata only holds an extensions object");
        }
        code = extensions_check(protocol, ops, member.value);
        member = op_member_previous(ops, &member);
    }
    return code;
}

uint32_t metadata_finish(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t code = metadata_check(protocol);
    if (code != 0) {
        return code;
    }
    RecordsSurfaceMetadata *record = outbox_start(outbox, records_kind_surface_metadata);
    if (record == NULL) {
        return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
    }
    record->surface = RECORDS_NONE;
    code = program_store(protocol, &record->metadata);
    if (code == 0 && !outbox_finish(outbox)) {
        return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
    }
    return code;
}

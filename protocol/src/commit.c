#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"
#include "protocol/src/held.h"

static const uint8_t surface_path[] = "/surfaceId";
static const uint8_t data_model_path[] = "/dataModel";

static uint32_t fail_path(Protocol *protocol, uint32_t code, const char *message, const uint8_t *path) {
    ProtocolText text = {path, text_size((const char *)path)};
    return protocol_fail_at(protocol, code, message, &text);
}

static uint32_t require_surface(Protocol *protocol) {
    if (!protocol->message.surface_id.present) {
        return fail_path(protocol, records_code_validation_failed, "surfaceId is required", surface_path);
    }
    protocol->message.surface = surface_find(protocol, &protocol->message.surface_id);
    return 0;
}

static bool surface_lost(const Protocol *protocol) {
    const ProtocolName *lost = &protocol->surfaces.lost;
    const ProtocolName *name = &protocol->message.surface_id;
    return lost->present && lost->length == name->length && memcmp(lost->text, name->text, name->length) == 0;
}

static uint32_t require_active(Protocol *protocol) {
    uint32_t code = require_surface(protocol);
    if (code != 0 || protocol->message.surface != RECORDS_NONE) {
        return code;
    }
    if (!surface_lost(protocol)) {
        return fail_path(protocol, records_code_integrity_error, "Surface is not active; send createSurface first", surface_path);
    }
    bool told = protocol->surfaces.lost_told;
    protocol->surfaces.lost_told = true;
    const char *text = told ? NULL : "Surface is not active: its createSurface was refused; what follows for it is dropped";
    return fail_path(protocol, records_code_integrity_error, text, surface_path);
}

static uint32_t outbox_full(Protocol *protocol) {
    ProtocolText empty = {NULL, 0};
    return protocol_fail_at(protocol, records_code_validation_failed, limit_message, &empty);
}

static uint32_t check_create_room(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (message->data_root == 0 && node_free_count(protocol) == 0) {
        return fail_path(protocol, records_code_data_error, limit_data, data_model_path);
    }
    if (message->catalog_slot == RECORDS_NONE) {
        ProtocolText none = {NULL, 0};
        message->catalog_slot = catalog_add(protocol, &none);
    }
    return message->catalog_slot == RECORDS_NONE ? fail_path(protocol, records_code_validation_failed, "Catalog cap reached", surface_path) : 0;
}

static uint32_t check_data_room(Protocol *protocol) {
    ProtocolRoom root = {protocol->message.data_root == 0 ? 1 : 0, 0};
    return room_enough(protocol, 0, &root) ? 0 : fail_path(protocol, records_code_data_error, limit_data, data_model_path);
}

static uint32_t check_component_room(Protocol *protocol) {
    static const uint8_t path[] = "/components";
    bool enough = slot_settled(protocol) <= protocol->slots.renderer_rows;
    return enough ? 0 : fail_path(protocol, records_code_validation_failed, limit_components, path);
}

static uint32_t check_components(Protocol *protocol, uint32_t catalog) {
    slot_resolve_pending(protocol, protocol->message.surface);
    uint32_t code = check_component_room(protocol);
    code = code != 0 ? code : validate_components(protocol, catalog);
    return code != 0 ? code : held_check(protocol);
}

static const uint8_t catalog_path[] = "/catalogId";

static uint32_t check_create_catalog(Protocol *protocol) {
    uint32_t slot = protocol->message.catalog_slot;
    ProtocolText name = catalog_name(protocol, slot);
    if (protocol->catalogs.configured_count > 0 && name.length > 0 && !catalog_usable(protocol, slot)) {
        return fail_path(protocol, records_code_catalog_not_found, "Catalog not found", catalog_path);
    }
    return 0;
}

static uint32_t check_create(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t code = require_surface(protocol);
    if (code != 0) {
        return code;
    }
    if (message->surface != RECORDS_NONE) {
        return fail_path(protocol, records_code_integrity_error, "Surface is already active; send updateComponents, or deleteSurface first", surface_path);
    }
    message->surface = surface_vacant(protocol);
    if (message->surface == RECORDS_NONE) {
        return fail_path(protocol, records_code_validation_failed, "Surface cap reached", surface_path);
    }
    return check_create_room(protocol);
}

static uint32_t commit_create(Protocol *protocol) {
    uint32_t code = check_create(protocol);
    code = code != 0 ? code : check_create_catalog(protocol);
    code = code != 0 ? code : late_calls(protocol);
    code = code != 0 ? code : check_data_room(protocol);
    if (code != 0) {
        return code;
    }
    code = check_components(protocol, protocol->message.catalog_slot);
    if (code != 0 || protocol->message.data_root == 0) {
        return code;
    }
    if (!flat_tree(protocol, protocol->message.data_root, 0)) {
        return protocol->message.flat_failed ? protocol_fail(protocol, records_code_data_error, "Data path exceeds the flat path cap") : outbox_full(protocol);
    }
    return 0;
}

static uint32_t commit_components(Protocol *protocol) {
    uint32_t code = require_active(protocol);
    return code != 0 ? code : check_components(protocol, protocol->surfaces.catalog[protocol->message.surface]);
}

static uint32_t commit_delete(Protocol *protocol) {
    uint32_t code = require_surface(protocol);
    if (code != 0 || protocol->message.surface == RECORDS_NONE) {
        return code;
    }
    RecordsSurfaceDelete *record = outbox_start(&protocol->outbox, records_kind_surface_delete);
    if (record == NULL || !outbox_finish(&protocol->outbox)) {
        return outbox_full(protocol);
    }
    return 0;
}

static const uint8_t component_path[] = "/componentId";
static const uint8_t lines_path[] = "/lines";

static void log_word(Protocol *protocol, size_t field, uint32_t value) {
    memcpy(outbox_bytes(&protocol->outbox) + protocol->message.log_record + field, &value, sizeof value);
}

static uint32_t commit_log(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t code = require_active(protocol);
    if (code != 0) {
        return code;
    }
    if (!message->log_named) {
        return fail_path(protocol, records_code_validation_failed, "componentId is required", component_path);
    }
    if (!message->log_lines) {
        return fail_path(protocol, records_code_validation_failed, "lines is required", lines_path);
    }
    slot_resolve_pending(protocol, message->surface);
    log_word(protocol, offsetof(RecordsLogAppend, component), message->log_slot);
    log_word(protocol, offsetof(RecordsLogAppend, flags), message->log_clear ? records_log_clear : 0);
    return 0;
}

static uint32_t commit_kind(Protocol *protocol) {
    switch (protocol->message.kind) {
    case message_create_surface:
        return commit_create(protocol);
    case message_update_components:
        return commit_components(protocol);
    case message_update_data_model:
        return require_active(protocol) == 0 ? commit_data(protocol) : records_code_integrity_error;
    case message_delete_surface:
        return commit_delete(protocol);
    case message_call_renderer_function:
        return commit_call(protocol);
    case message_agent_function_response:
        return commit_response(protocol);
    case message_none:
        return fail_path(protocol, records_code_validation_failed, "Message has no message kind", (const uint8_t *)"");
    default:
        return commit_log(protocol);
    }
}

uint32_t commit_version_one(Protocol *protocol) {
    return commit_kind(protocol);
}

static bool write_surface_create(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsSurfaceCreate *record = outbox_start(outbox, records_kind_surface_create);
    if (record == NULL) {
        return false;
    }
    ProtocolText catalog = catalog_name(protocol, message->catalog_slot);
    record->catalog = message->catalog_slot;
    record->flags = message->send_data_model ? records_surface_send_data_model : 0;
    record->surface_id = outbox_tail(outbox, message->surface_id.text, message->surface_id.length);
    record->catalog_id = outbox_tail(outbox, catalog.bytes, catalog.length);
    return outbox_finish(outbox);
}

static bool write_header(Protocol *protocol) {
    uint32_t middle = protocol->outbox.used;
    bool written = catalog_announce(protocol);
    if (written && protocol->message.kind == message_create_surface) {
        protocol->surfaces.lost.present = protocol->surfaces.lost.present && !surface_lost(protocol);
        written = write_surface_create(protocol);
    }
    if (written) {
        outbox_rotate(&protocol->outbox, protocol->message.start, middle);
    }
    return written;
}

static bool write_commit(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsCommit *record = outbox_start(outbox, records_kind_commit);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = outbox->sequence;
    record->message = outbox->messages;
    return outbox_finish(outbox);
}

static void apply_ending(Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    if (message->kind == message_delete_surface && message->surface != RECORDS_NONE) {
        surface_destroy(protocol, message->surface);
    }
    if (message->kind == message_agent_function_response) {
        response_settle(protocol);
    }
}

static void apply_kind(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t surface = message->surface;
    if (message->kind == message_create_surface) {
        uint32_t root = message->data_root != 0 ? message->data_root : node_allocate(protocol, node_object);
        surface_activate(protocol, surface, root);
        message->data_root = 0;
    }
    if (message->kind == message_create_surface || message->kind == message_update_components || message->kind == message_append_log) {
        slot_apply_pending(protocol, surface);
        apply_components(protocol);
        held_apply(protocol);
        weights_look(protocol);
    }
    if (message->kind == message_update_data_model) {
        data_apply(protocol, &protocol->surfaces.data_root[surface], message->data_root);
        message->data_root = 0;
    }
    apply_ending(protocol);
}

static uint32_t commit_version(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (!message->has_version) {
        return fail_path(protocol, records_code_validation_failed, "Missing required version field; it is \"1.0\"", (const uint8_t *)"");
    }
    if (message->version == RECORDS_NONE) {
        return fail_path(protocol, records_code_validation_failed, "Unsupported protocol version; send \"1.0\"", (const uint8_t *)"");
    }
    return version_dispatch(protocol);
}

static bool write_ending(Protocol *protocol, bool over) {
    if (!write_header(protocol) || (over && !shortage_tell(protocol, 0))) {
        return false;
    }
    patch_records(protocol);
    return write_commit(protocol);
}

uint32_t commit_message(Protocol *protocol) {
    uint32_t code = commit_version(protocol);
    if (code != 0 || protocol->message.failed || protocol->message.ignored) {
        return code;
    }
    bool over = shortage_over(protocol);
    if (!write_ending(protocol, over)) {
        return outbox_full(protocol);
    }
    protocol->outbox.sequence++;
    protocol->outbox.messages++;
    apply_kind(protocol);
    catalog_commit(protocol);
    slot_commit(protocol);
    outbox_commit(&protocol->outbox);
    if (over) {
        shortage_open(protocol);
    }
    return 0;
}

void message_rollback(Protocol *protocol) {
    outbox_rewind(&protocol->outbox, protocol->outbox.committed);
    slot_rollback(protocol);
    catalog_rollback(protocol);
    node_free_tree(protocol, protocol->message.data_root);
    protocol->message.data_root = 0;
}

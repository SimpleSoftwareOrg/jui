#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { template_pairs_max = 2, ops_per_pair = 2, wrapped_event_min_ops = 3, event_wrapper_ops = 2 };

static uint32_t outbox_full(Protocol *protocol) {
    return protocol_fail(protocol, records_code_validation_failed, limit_message);
}

RecordsProperty *property_start(Protocol *protocol, uint32_t value) {
    ProtocolComponent *component = &protocol->message.component;
    RecordsProperty *record = outbox_start(&protocol->outbox, records_kind_property);
    if (record == NULL) {
        return NULL;
    }
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    record->key = component->key_role == role_accessibility ? frame_top(protocol)->current : RECORDS_NONE;
    record->value = value;
    record->flags = component->key_role == role_action ? records_property_action : 0;
    record->key_name = outbox_tail(&protocol->outbox, protocol->message.key.text, protocol->message.key.length);
    return record;
}

uint32_t property_done(Protocol *protocol) {
    if (!outbox_finish(&protocol->outbox)) {
        return outbox_full(protocol);
    }
    protocol->message.component.records++;
    protocol->message.component.properties++;
    return 0;
}

static uint32_t child_record(Protocol *protocol, const JsonEvent *event);

static void fill_plain(Protocol *protocol, RecordsProperty *record, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    if (event->kind == json_event_number) {
        record->number = number_parse(&text);
    }
    record->number = event->kind == json_event_true ? 1.0 : record->number;
    if (event->kind == json_event_string) {
        record->text = outbox_tail(&protocol->outbox, event->text, event->length);
    }
}

uint32_t property_plain(Protocol *protocol, const JsonEvent *event) {
    static const uint32_t values[] = {records_value_null, records_value_null, records_value_null, records_value_null,
                                      records_value_null, records_value_null, records_value_null, records_value_string,
                                      records_value_number, records_value_boolean, records_value_boolean, records_value_null};
    uint32_t role = protocol->message.component.key_role;
    if (role == role_child && event->kind == json_event_string) {
        return child_record(protocol, event);
    }
    if (role == role_metadata && event->kind != json_event_null) {
        return protocol_fail(protocol, records_code_validation_failed, "metadata must be an object");
    }
    RecordsProperty *record = property_start(protocol, values[event->kind]);
    if (record == NULL) {
        return outbox_full(protocol);
    }
    fill_plain(protocol, record, event);
    return property_done(protocol);
}

static uint32_t reference_slot(Protocol *protocol, const ProtocolText *text, uint32_t *slot) {
    if (text->length > protocol_id_cap) {
        return protocol_fail(protocol, records_code_validation_failed, "Child reference exceeds the atom caps");
    }
    return component_intern(protocol, text, slot);
}

static RecordsChildren *children_start(Protocol *protocol, uint32_t count) {
    RecordsChildren *record = outbox_start(&protocol->outbox, records_kind_children);
    if (record == NULL) {
        return NULL;
    }
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = outbox_tail(&protocol->outbox, protocol->message.key.text, protocol->message.key.length);
    return record;
}

static uint32_t children_done(Protocol *protocol) {
    if (!outbox_finish(&protocol->outbox)) {
        return outbox_full(protocol);
    }
    protocol->message.component.records++;
    return 0;
}

static uint32_t child_record(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    return children_single(protocol, &text);
}

static uint32_t list_open(Protocol *protocol) {
    if (children_start(protocol, 0) == NULL) {
        return outbox_full(protocol);
    }
    protocol->message.component.list_start = outbox_align(&protocol->outbox);
    return 0;
}

static uint32_t list_add(Protocol *protocol, const ProtocolText *text) {
    uint32_t slot = RECORDS_NONE;
    uint32_t code = reference_slot(protocol, text, &slot);
    if (code != 0) {
        return code;
    }
    return outbox_append(&protocol->outbox, &slot, sizeof slot) ? 0 : outbox_full(protocol);
}

static uint32_t list_end(Protocol *protocol, uint32_t count) {
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsChildren *record = outbox_record(outbox);
    record->count = count;
    record->list = outbox_span(outbox, protocol->message.component.list_start);
    return children_done(protocol);
}

uint32_t children_single(Protocol *protocol, const ProtocolText *text) {
    uint32_t code = list_open(protocol);
    code = code != 0 ? code : list_add(protocol, text);
    return code != 0 ? code : list_end(protocol, 1);
}

static uint32_t list_record(Protocol *protocol, uint32_t count) {
    uint32_t code = list_open(protocol);
    for (uint32_t i = 0; i < count && code == 0; i++) {
        ProtocolText text = op_text(protocol, i);
        code = list_add(protocol, &text);
    }
    return code != 0 ? code : list_end(protocol, count);
}

uint32_t list_begin(Protocol *protocol, const JsonEvent *event) {
    program_begin(protocol, event);
    protocol->message.component.listing = true;
    return list_open(protocol);
}

bool list_keeps(Protocol *protocol, const JsonEvent *event) {
    if (event->kind == json_event_string) {
        return true;
    }
    ProtocolOutbox *outbox = &protocol->outbox;
    for (uint32_t place = outbox->record + protocol->message.component.list_start; place < outbox->used; place += sizeof(uint32_t)) {
        uint32_t slot = RECORDS_NONE;
        memcpy(&slot, outbox_view(outbox) + place, sizeof slot);
        ProtocolText text = slot_text(protocol, slot);
        records_program_text(&protocol->program, records_op_string, text.bytes, text.length);
    }
    outbox_abandon(outbox);
    protocol->message.component.listing = false;
    return false;
}

uint32_t list_item(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    return list_add(protocol, &text);
}

uint32_t list_close(Protocol *protocol, const ProtocolFrame *frame) {
    uint32_t count = frame->elements;
    protocol->message.component.listing = false;
    frame_pop(protocol);
    return list_end(protocol, count);
}

static bool is_list(const Protocol *protocol) {
    const RecordsProgramWriter *program = &protocol->program;
    uint32_t last = program->op_count - 1;
    if (program->ops[last].code != records_op_list || program->ops[last].count != last) {
        return false;
    }
    for (uint32_t i = 0; i < last; i++) {
        if (program->ops[i].code != records_op_string) {
            return false;
        }
    }
    return true;
}

static uint32_t template_part(const Protocol *protocol, uint32_t pair, ProtocolText *ident, ProtocolText *path) {
    ProtocolText key = op_text(protocol, pair * ops_per_pair);
    ProtocolText value = op_text(protocol, pair * ops_per_pair + 1);
    bool strings = protocol->program.ops[pair * ops_per_pair].code == records_op_string &&
                   protocol->program.ops[pair * ops_per_pair + 1].code == records_op_string;
    if (strings && text_is(&key, "componentId") && ident->bytes == NULL) {
        *ident = value;
        return 1;
    }
    if (strings && text_is(&key, "path") && path->bytes == NULL) {
        *path = value;
        return 1;
    }
    return 0;
}

static bool is_template(const Protocol *protocol, ProtocolText *ident, ProtocolText *path) {
    const RecordsProgramWriter *program = &protocol->program;
    uint32_t last = program->op_count - 1;
    uint32_t pairs = program->ops[last].count;
    if (program->ops[last].code != records_op_object || pairs == 0 || pairs > template_pairs_max || last != pairs * ops_per_pair) {
        return false;
    }
    uint32_t found = 0;
    for (uint32_t pair = 0; pair < pairs; pair++) {
        found += template_part(protocol, pair, ident, path);
    }
    return found == pairs && ident->bytes != NULL && path->bytes != NULL;
}

static uint32_t template_record(Protocol *protocol, const ProtocolText *ident, const ProtocolText *path) {
    uint32_t slot = RECORDS_NONE;
    uint32_t code = reference_slot(protocol, ident, &slot);
    if (code != 0) {
        return code;
    }
    RecordsChildren *record = children_start(protocol, 0);
    if (record == NULL) {
        return outbox_full(protocol);
    }
    record->template = slot;
    record->path = outbox_tail(&protocol->outbox, path->bytes, path->length);
    return children_done(protocol);
}

uint32_t children_convert(Protocol *protocol, bool *converted) {
    ProtocolText ident = {NULL, 0};
    ProtocolText path = {NULL, 0};
    *converted = false;
    if (protocol->program.failed || protocol->program.op_count == 0) {
        return 0;
    }
    if (is_list(protocol)) {
        *converted = true;
        return list_record(protocol, protocol->program.op_count - 1);
    }
    if (is_template(protocol, &ident, &path)) {
        *converted = true;
        return template_record(protocol, &ident, &path);
    }
    return 0;
}

static bool property_binds(const Protocol *protocol) {
    const ProtocolCatalog *catalog = NULL;
    const CatalogType *entry = component_entry(protocol, component_catalog(protocol), &catalog);
    ProtocolText key = name_text(&protocol->message.key);
    uint32_t index = entry == NULL ? RECORDS_NONE : catalog_member(catalog, entry->first, entry->count, &key);
    return index != RECORDS_NONE && kind_takes(catalog, &catalog->properties[entry->first + index], shape_path, NULL);
}

uint32_t program_store(Protocol *protocol, RecordsSpan *span) {
    uint32_t offset = outbox_align(&protocol->outbox);
    uint32_t room = 0;
    uint8_t *cursor = outbox_cursor(&protocol->outbox, &room);
    uint32_t length = records_program_finish(&protocol->program, cursor, room);
    if (protocol->program.failed || (length > 0 && !records_program_check(cursor, length, false))) {
        protocol->message.component.binds = property_binds(protocol);
        return protocol_fail(protocol, records_code_validation_failed, protocol_limits[protocol_limit_value_ops].message);
    }
    if (length == 0) {
        return outbox_full(protocol);
    }
    outbox_advance(&protocol->outbox, length);
    *span = outbox_span(&protocol->outbox, offset);
    return 0;
}

static uint32_t property_program(Protocol *protocol, RecordsProperty *record) {
    uint32_t code = program_store(protocol, &record->text);
    return code != 0 ? code : property_done(protocol);
}

static bool event_wrapped(const Protocol *protocol) {
    const RecordsProgramWriter *program = &protocol->program;
    uint32_t last = program->op_count - 1;
    if (program->failed || program->op_count < wrapped_event_min_ops || program->ops[last].code != records_op_object || program->ops[last].count != 1) {
        return false;
    }
    ProtocolText key = op_text(protocol, 0);
    bool keyed = program->ops[0].code == records_op_string && program->ops[0].offset == 0 && text_is(&key, "event");
    return keyed && program->ops[last - 1].code == records_op_object;
}

static void unwrap_event(RecordsProgramWriter *program) {
    uint32_t key_bytes = program->ops[0].length;
    uint32_t inner = program->op_count - event_wrapper_ops;
    memmove(program->ops, program->ops + 1, inner * sizeof program->ops[0]);
    program->op_count = inner;
    memmove(program->pool, program->pool + key_bytes, program->pool_used - key_bytes);
    program->pool_used -= key_bytes;
    for (uint32_t i = 0; i < inner; i++) {
        program->ops[i].offset -= program->ops[i].length > 0 ? key_bytes : 0;
    }
}

uint32_t property_finish(Protocol *protocol) {
    bool converted = false;
    uint32_t role = protocol->message.component.key_role;
    uint32_t code = role == role_children ? children_convert(protocol, &converted) : 0;
    code = code == 0 && role == role_metadata ? metadata_check(protocol) : code;
    if (code != 0 || converted) {
        return code;
    }
    bool event = role == role_action && event_wrapped(protocol);
    if (event) {
        unwrap_event(&protocol->program);
    }
    RecordsProperty *record = property_start(protocol, records_value_program);
    if (record == NULL) {
        return outbox_full(protocol);
    }
    record->flags |= event ? records_property_event : 0;
    return property_program(protocol, record);
}

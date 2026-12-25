#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

enum {
    told_bits = 8,
    accepts_null = 1,
    accepts_string = 2,
    accepts_number = 4,
    accepts_boolean = 8,
    accepts_call = 16,
    accepts_object = 32,
    accepts_list = 64,
    accepts_children = 128,
    accepts_path = 256,
    accepts_all = 511,
    accepts_dynamic = accepts_call | accepts_path,
    accepts_literal = accepts_string | accepts_number | accepts_boolean,
    accepts_value = accepts_literal | accepts_dynamic | accepts_object | accepts_list
};

static const uint16_t kind_accepts[catalog_kind_count] = {
    [catalog_kind_any] = accepts_all,
    [catalog_kind_string] = accepts_string,
    [catalog_kind_number] = accepts_number,
    [catalog_kind_boolean] = accepts_boolean,
    [catalog_kind_dynamic_string] = accepts_string | accepts_dynamic,
    [catalog_kind_dynamic_number] = accepts_number | accepts_dynamic,
    [catalog_kind_dynamic_boolean] = accepts_boolean | accepts_dynamic,
    [catalog_kind_dynamic_string_list] = accepts_list | accepts_dynamic,
    [catalog_kind_dynamic_value] = accepts_value,
    [catalog_kind_component_id] = accepts_string | accepts_children,
    [catalog_kind_component_list] = accepts_list | accepts_children,
    [catalog_kind_child_list] = accepts_list | accepts_children,
    [catalog_kind_action] = accepts_object,
    [catalog_kind_enum] = accepts_string,
    [catalog_kind_dynamic_enum] = accepts_string | accepts_dynamic | accepts_object,
    [catalog_kind_object] = accepts_object,
    [catalog_kind_array] = accepts_list,
    [catalog_kind_void] = accepts_all,
    [catalog_kind_validation] = accepts_all,
    [catalog_kind_binding] = accepts_path,
};

static const uint8_t op_shapes[records_op_count] = {
    [records_op_null] = shape_null,
    [records_op_true] = shape_boolean,
    [records_op_false] = shape_boolean,
    [records_op_number] = shape_number,
    [records_op_string] = shape_string,
    [records_op_list] = shape_list,
    [records_op_object] = shape_object,
    [records_op_path] = shape_path,
    [records_op_call] = shape_dynamic,
    [records_op_index] = shape_dynamic,
    [records_op_component] = shape_dynamic,
    [records_op_concat] = shape_dynamic,
};

uint32_t shape_of_op(uint32_t code) {
    return code < records_op_count ? op_shapes[code] : shape_null;
}

bool kind_takes(const ProtocolCatalog *catalog, const CatalogProperty *property, uint32_t shape, const ProtocolText *literal) {
    uint32_t kind = property->kind < catalog_kind_count ? property->kind : catalog_kind_any;
    if ((kind_accepts[kind] & ((uint32_t)1 << shape)) == 0) {
        return false;
    }
    bool listed = kind == catalog_kind_enum || kind == catalog_kind_dynamic_enum;
    if (!listed || shape != shape_string || property->count == 0) {
        return true;
    }
    return catalog_listed(catalog_names_owner(catalog, property), property->first, property->count, literal);
}

ProtocolText record_key_text(const Protocol *protocol, uint32_t place) {
    RecordsSpan span = {0, 0};
    uint32_t kind = outbox_record_kind(&protocol->outbox, place);
    size_t offset = kind == records_kind_property ? offsetof(RecordsProperty, key_name) : offsetof(RecordsChildren, key_name);
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    memcpy(&span, record + offset, sizeof span);
    ProtocolText text = {record + span.offset, span.length};
    return text;
}

static uint32_t program_shape(const uint8_t *record, RecordsSpan span) {
    RecordsProgram program = {0, 0};
    RecordsOp root = {0, 0, 0, 0, 0};
    if (span.length < sizeof program) {
        return shape_null;
    }
    memcpy(&program, record + span.offset, sizeof program);
    if (program.op_count == 0 || !records_program_op(record + span.offset, span.length, program.op_count - 1, &root)) {
        return shape_null;
    }
    return shape_of_op(root.code);
}

static uint32_t record_shape(const Protocol *protocol, uint32_t place, ProtocolText *literal) {
    static const uint8_t value_shapes[] = {shape_null, shape_boolean, shape_number, shape_string, shape_object, shape_list};
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    RecordsProperty property;
    if (outbox_record_kind(&protocol->outbox, place) == records_kind_children) {
        return shape_children;
    }
    memcpy(&property, record, sizeof property);
    literal->bytes = record + property.text.offset;
    literal->length = property.text.length;
    if (property.value == records_value_program) {
        return program_shape(record, property.text);
    }
    if (property.value == records_value_number) {
        literal->bytes = record + offsetof(RecordsProperty, number);
        literal->length = sizeof property.number;
    }
    return property.value < sizeof value_shapes ? value_shapes[property.value] : shape_null;
}

typedef struct {
    const ProtocolCatalog *catalog;
    const CatalogType *entry;
} SchemaScope;

static AnswerPlace whole_place(const ProtocolText *key) {
    return (AnswerPlace){*key, RECORDS_NONE, {NULL, 0}};
}

static void store_key(Protocol *protocol, uint32_t place, uint32_t index) {
    uint32_t kind = outbox_record_kind(&protocol->outbox, place);
    size_t offset = kind == records_kind_property ? offsetof(RecordsProperty, key) : offsetof(RecordsChildren, key);
    memcpy(outbox_bytes(&protocol->outbox) + place + offset, &index, sizeof index);
}

static bool numbered(const Protocol *protocol, uint32_t place, const SchemaScope *scope, const CatalogProperty *property) {
    bool listed = property->kind == catalog_kind_enum || property->kind == catalog_kind_dynamic_enum;
    bool package = (scope->catalog->flags & catalog_package_layout) != 0;
    return package && listed && outbox_record_kind(&protocol->outbox, place) == records_kind_property;
}

static void number_enum(Protocol *protocol, uint32_t place, const SchemaScope *scope, const CatalogProperty *property) {
    if (!numbered(protocol, place, scope, property)) {
        return;
    }
    uint8_t *bytes = outbox_bytes(&protocol->outbox) + place;
    RecordsProperty record;
    memcpy(&record, bytes, sizeof record);
    ProtocolText literal = {bytes + record.text.offset, record.text.length};
    bool named = record.value == records_value_string;
    uint32_t index = named ? catalog_listed_at(catalog_names_owner(scope->catalog, property), property->first, property->count, &literal) : RECORDS_NONE;
    if (index == RECORDS_NONE) {
        return;
    }
    record.value = records_value_number;
    record.number = index + 1;
    record.text = (RecordsSpan){0, 0};
    memcpy(bytes, &record, sizeof record);
}

static void check_envelope(Protocol *protocol, const ProtocolText *key, const CatalogType *entry) {
    if (text_is(key, "@checks") && (entry->flags & catalog_type_checkable) == 0) {
        AnswerPlace place = whole_place(key);
        answer_plain(protocol, &place, "not for this component; its type is not checkable", NULL);
    }
}

bool already_told(Protocol *protocol, uint32_t hash) {
    uint32_t bit = hash % (protocol_told_bytes * told_bits);
    uint32_t mask = 1U << bit % told_bits;
    uint8_t *told = &protocol->told[bit / told_bits];
    bool before = (*told & mask) != 0;
    *told = (*told | mask) & UINT8_MAX;
    return before;
}

static bool told_before(Protocol *protocol, const SchemaScope *scope, const ProtocolText *key) {
    ProtocolText type = catalog_text(scope->catalog, scope->entry->name);
    return already_told(protocol, hash_text(hash_text(0, &type), key));
}

static void check_unknown(Protocol *protocol, const AnswerPlace *place, const SchemaScope *scope) {
    bool refused = protocol->strict || (scope->entry->flags & catalog_type_closed) != 0;
    if (!refused && told_before(protocol, scope, &place->key)) {
        return;
    }
    protocol->message.answer_spare += refused ? 0 : 1;
    answer_plain(protocol, place, "unknown; one of ", &(AnswerRows){scope->catalog, scope->entry->first, scope->entry->count, false});
}

static void check_record(Protocol *protocol, uint32_t place, const SchemaScope *scope) {
    ProtocolText key = record_key_text(protocol, place);
    AnswerPlace whole = whole_place(&key);
    AnswerValue given = {shape_null, {NULL, 0}};
    uint32_t index = catalog_member(scope->catalog, scope->entry->first, scope->entry->count, &key);
    if (index == RECORDS_NONE) {
        check_unknown(protocol, &whole, scope);
        return;
    }
    store_key(protocol, place, catalog_slot(scope->catalog, scope->entry->first, index));
    given.shape = record_shape(protocol, place, &given.literal);
    AnswerRow row = {scope->catalog, scope->entry->first + index, NULL, 0};
    if (answer_value(protocol, &whole, &given, &row)) {
        return;
    }
    const CatalogProperty *property = &scope->catalog->properties[row.row];
    constraint_members(protocol, place, scope->catalog, row.row);
    number_enum(protocol, place, scope, property);
}

static void check_entry(Protocol *protocol, uint32_t place, const SchemaScope *scope) {
    ProtocolText key = record_key_text(protocol, place);
    if (outbox_record_kind(&protocol->outbox, place) == records_kind_children && location_is_nested(&key)) {
        return;
    }
    if (key.length > 0 && key.bytes[0] == '@') {
        check_envelope(protocol, &key, scope->entry);
        return;
    }
    check_record(protocol, place, scope);
}

static bool component_has(const Protocol *protocol, uint32_t place, const ProtocolText *name) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t cursor = place + outbox_record_length(outbox, place);
    for (; cursor < outbox->used && outbox_record_kind(outbox, cursor) != records_kind_component; cursor += outbox_record_length(outbox, cursor)) {
        ProtocolText key = record_key_text(protocol, cursor);
        if (key.length == name->length && memcmp(key.bytes, name->bytes, name->length) == 0) {
            return true;
        }
    }
    return false;
}

static void check_required(Protocol *protocol, uint32_t place, const SchemaScope *scope) {
    for (uint32_t i = 0; i < scope->entry->count; i++) {
        const CatalogProperty *property = &scope->catalog->properties[scope->entry->first + i];
        ProtocolText name = catalog_text(scope->catalog, property->name);
        if ((property->flags & catalog_property_required) != 0 && !component_has(protocol, place, &name)) {
            AnswerPlace whole = whole_place(&name);
            answer_plain(protocol, &whole, "missing", NULL);
        }
    }
}

static uint32_t tell_undrawn(Protocol *protocol, const SchemaScope *scope) {
    static const ProtocolText whole = {NULL, 0};
    if (type_is_undrawn(scope->catalog->catalog_id, scope->catalog->strings + scope->entry->name) && !told_before(protocol, scope, &whole)) {
        answer_undrawn(protocol);
    }
    return 0;
}

uint32_t schema_check(Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog, uint32_t type) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    SchemaScope scope = {catalog, &catalog->types[type]};
    answer_open(protocol);
    if ((scope.entry->flags & catalog_type_declared) == 0) {
        return 0;
    }
    uint32_t cursor = place + outbox_record_length(outbox, place);
    for (; cursor < outbox->used && outbox_record_kind(outbox, cursor) != records_kind_component; cursor += outbox_record_length(outbox, cursor)) {
        check_entry(protocol, cursor, &scope);
    }
    check_required(protocol, place, &scope);
    uint32_t code = answer_close(protocol);
    return code != 0 ? code : tell_undrawn(protocol, &scope);
}

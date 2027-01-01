#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"
#include "rt/conv.h"

enum { link_none = UINT16_MAX, decimal_base = 10, member_pair = 2 };

typedef struct {
    uint16_t *parent;
    uint16_t *member;
} OpLinks;

typedef struct {
    const CatalogScope *scope;
    ProtocolText name;
    uint32_t key;
    OpLinks links;
} NestedWalk;

typedef struct {
    uint8_t *bytes;
    uint32_t start;
    bool overflow;
} Pointer;

__attribute__((minsize)) static void link_children(const RecordsOp *ops, uint32_t container, const OpLinks *links) {
    bool object = ops[container].code == records_op_object;
    uint32_t items = object ? ops[container].count * member_pair : ops[container].count;
    uint32_t end = container;
    for (uint32_t item = items; item > 0 && end > 0; item--) {
        uint32_t last = end - 1;
        uint32_t start = op_subtree_start(ops, last);
        bool value = item % member_pair == 0 && start > 0;
        links->parent[last] = conv_low_u16(container);
        links->member[last] = conv_low_u16(object ? (value ? start - 1 : link_none) : item - 1);
        end = start;
    }
}

__attribute__((minsize)) static void link_ops(const RecordsProgramWriter *program, const OpLinks *links) {
    for (uint32_t entry = 0; entry < program->op_count; entry++) {
        links->parent[entry] = link_none;
    }
    for (uint32_t entry = 0; entry < program->op_count; entry++) {
        uint32_t code = program->ops[entry].code;
        if (code == records_op_list || code == records_op_object) {
            link_children(program->ops, entry, links);
        }
    }
}

static void prepend(Pointer *pointer, const uint8_t *bytes, uint32_t length) {
    if (pointer->overflow || length > pointer->start) {
        pointer->overflow = true;
        return;
    }
    pointer->start -= length;
    memcpy(pointer->bytes + pointer->start, bytes, length);
}

static void prepend_index(Pointer *pointer, uint32_t value) {
    static const uint8_t digit_text[] = "0123456789";
    uint32_t rest = value;
    do {
        prepend(pointer, &digit_text[rest % decimal_base], 1);
        rest /= decimal_base;
    } while (rest > 0);
}

__attribute__((minsize)) static void prepend_key(Pointer *pointer, const ProtocolText *key) {
    static const uint8_t tilde_zero[] = "~0";
    static const uint8_t tilde_one[] = "~1";
    for (uint32_t i = key->length; i > 0; i--) {
        uint8_t byte = key->bytes[i - 1];
        bool escaped = byte == '~' || byte == '/';
        const uint8_t *text = byte == '~' ? tilde_zero : tilde_one;
        prepend(pointer, escaped ? text : &key->bytes[i - 1], escaped ? member_pair : 1);
    }
}

static bool pointer_of(const Protocol *protocol, const OpLinks *links, uint32_t entry, Pointer *pointer) {
    static const uint8_t slash[] = "/";
    uint32_t node = entry;
    while (links->parent[node] != link_none) {
        uint32_t parent = links->parent[node];
        if (protocol->program.ops[parent].code == records_op_list) {
            prepend_index(pointer, links->member[node]);
        } else {
            ProtocolText key = op_text(protocol, links->member[node]);
            prepend_key(pointer, &key);
        }
        prepend(pointer, slash, 1);
        node = parent;
    }
    return node + 1 == protocol->program.op_count && !pointer->overflow;
}

static bool is_leaf(const Protocol *protocol, const OpLinks *links, uint32_t entry) {
    uint32_t parent = links->parent[entry];
    if (parent == link_none || protocol->program.ops[entry].code != records_op_string) {
        return false;
    }
    return protocol->program.ops[parent].code == records_op_list || links->member[entry] != link_none;
}

static uint32_t emit_reference(Protocol *protocol, const NestedWalk *walk, uint32_t entry) {
    uint32_t place = protocol->outbox.used;
    ProtocolText text = op_text(protocol, entry);
    uint32_t code = children_single(protocol, &text);
    uint32_t slot = catalog_slot(walk->scope->catalog, walk->scope->entry->first, walk->key);
    if (code == 0) {
        memcpy(outbox_bytes(&protocol->outbox) + place + offsetof(RecordsChildren, key), &slot, sizeof slot);
    }
    return code;
}

__attribute__((minsize)) static uint32_t leaf_reference(Protocol *protocol, const NestedWalk *walk, uint32_t entry) {
    ProtocolName *key = &protocol->message.key;
    Pointer pointer = {key->text, protocol_id_cap, false};
    if (!pointer_of(protocol, &walk->links, entry, &pointer)) {
        return 0;
    }
    prepend_key(&pointer, &walk->name);
    ProtocolText found = {pointer.bytes + pointer.start, protocol_id_cap - pointer.start};
    if (pointer.overflow || location_kind(walk->scope, &found) != catalog_kind_component_id) {
        return 0;
    }
    memmove(key->text, found.bytes, found.length);
    key->length = found.length;
    key->present = true;
    return emit_reference(protocol, walk, entry);
}

__attribute__((minsize)) uint32_t references_nested(Protocol *protocol, uint32_t place, const CatalogScope *scope, uint32_t key) {
    RecordsProperty property;
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    memcpy(&property, record, sizeof property);
    if (property.value != records_value_program || !program_load(protocol, record + property.text.offset, property.text.length)) {
        return 0;
    }
    NestedWalk walk = {scope, record_key_text(protocol, place), key, {protocol->tree.parent, protocol->tree.next}};
    link_ops(&protocol->program, &walk.links);
    uint32_t code = 0;
    for (uint32_t entry = 0; code == 0 && entry < protocol->program.op_count; entry++) {
        code = is_leaf(protocol, &walk.links, entry) ? leaf_reference(protocol, &walk, entry) : 0;
    }
    return code;
}

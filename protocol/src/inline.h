#ifndef JUI_PROTOCOL_SRC_INLINE_H
#define JUI_PROTOCOL_SRC_INLINE_H

#include <stddef.h>
#include <string.h>

#include "rt/conv.h"

enum { arena_block_header_bytes = 8, core_block_align_bytes = 4, single_value_ops = 2 };

__attribute__((warn_unused_result)) static inline uint32_t text_size(const char *text) {
    return conv_at_most_u32(strlen(text));
}

__attribute__((warn_unused_result)) static inline ProtocolText name_text(const ProtocolName *name) {
    ProtocolText text = {name->text, name->length};
    return text;
}

__attribute__((warn_unused_result)) static inline uint32_t arena_room(const ProtocolArena *arena) {
    return arena->capacity - arena->used;
}

__attribute__((warn_unused_result)) static inline uint32_t arena_block_bytes(uint32_t length) {
    return arena_block_header_bytes + length;
}

static inline void arena_commit(ProtocolArena *arena) {
    arena->mark = arena->used;
}

__attribute__((warn_unused_result)) static inline uint8_t *outbox_bytes(ProtocolOutbox *outbox) {
    return (uint8_t *)outbox->words;
}

__attribute__((warn_unused_result)) static inline const uint8_t *outbox_view(const ProtocolOutbox *outbox) {
    return (const uint8_t *)outbox->words;
}

static inline void outbox_advance(ProtocolOutbox *outbox, uint32_t length) {
    outbox->used += length;
}

__attribute__((warn_unused_result)) static inline void *outbox_record(ProtocolOutbox *outbox) {
    return outbox_bytes(outbox) + outbox->record;
}

static inline void outbox_abandon(ProtocolOutbox *outbox) {
    outbox->used = outbox->record;
    outbox->open = false;
}

static inline void outbox_rewind(ProtocolOutbox *outbox, uint32_t position) {
    outbox->used = position;
    outbox->open = false;
    outbox->failed = false;
}

static inline void outbox_commit(ProtocolOutbox *outbox) {
    outbox->committed = outbox->used;
}

__attribute__((warn_unused_result)) static inline uint32_t outbox_record_length(const ProtocolOutbox *outbox, uint32_t position) {
    uint32_t length = 0;
    memcpy(&length, outbox_view(outbox) + position, sizeof length);
    return length;
}

__attribute__((warn_unused_result)) static inline uint32_t outbox_record_kind(const ProtocolOutbox *outbox, uint32_t position) {
    RecordsHeader header = {0, 0, 0, 0};
    memcpy(&header, outbox_view(outbox) + position, sizeof header);
    return header.kind;
}

__attribute__((warn_unused_result)) bool xid_identifier(const uint8_t *bytes, uint32_t length);

__attribute__((warn_unused_result)) static inline bool text_identifier(const ProtocolText *text) {
    return xid_identifier(text->bytes, text->length);
}

static inline void arena_open(ProtocolArena *arena, uint8_t *bytes, uint32_t capacity) {
    arena->bytes = bytes;
    arena->capacity = capacity;
    arena->used = 0;
    arena->mark = 0;
}

static inline void arena_set_owner(ProtocolArena *arena, uint32_t block, uint32_t owner) {
    memcpy(arena->bytes + block - sizeof owner, &owner, sizeof owner);
}

static inline void outbox_begin_message(ProtocolOutbox *outbox) {
    outbox->used = outbox->committed;
    outbox->limit = outbox->committed + protocol_record_outbox_bytes - protocol_record_reserve_bytes;
    outbox->open = false;
    outbox->failed = false;
}

static inline void outbox_drain(ProtocolOutbox *outbox, uint32_t length) {
    uint32_t waiting = outbox->committed - outbox->drained;
    outbox->drained += length < waiting ? length : waiting;
}

__attribute__((warn_unused_result)) static inline RecordsSpan outbox_span(const ProtocolOutbox *outbox, uint32_t offset) {
    RecordsSpan span = {offset, outbox->used - outbox->record - offset};
    span.offset = span.length == 0 ? 0 : span.offset;
    return span;
}

static inline void edges_open(Protocol *protocol) {
    protocol->edges.used = 0;
}

static inline void shortage_open(Protocol *protocol) {
    protocol->shortage.surface = RECORDS_NONE;
}

__attribute__((warn_unused_result)) static inline uint32_t node_free_count(const Protocol *protocol) {
    return protocol_node_cap - protocol->data.live;
}

__attribute__((warn_unused_result)) static inline uint32_t room_text(uint32_t length) {
    return arena_block_header_bytes + (length + core_block_align_bytes - 1) / core_block_align_bytes * core_block_align_bytes;
}

__attribute__((warn_unused_result)) static inline uint32_t data_error(Protocol *protocol, const char *detail) {
    protocol->path.detail = detail;
    return records_code_data_error;
}

__attribute__((warn_unused_result)) static inline ProtocolText path_segment(const Protocol *protocol, uint32_t segment) {
    ProtocolText text = {protocol->path.text + protocol->path.start[segment], protocol->path.length[segment]};
    return text;
}

__attribute__((warn_unused_result)) static inline ProtocolFrame *frame_top(Protocol *protocol) {
    return &protocol->message.frames[protocol->message.depth];
}

static inline void frame_pop(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    message->key_path_length = message->frames[message->depth].segment_start;
    message->depth--;
}

__attribute__((warn_unused_result)) static inline uint32_t batch_base(const Protocol *protocol) {
    return protocol->batch.mode == batch_open ? protocol->batch.depth : 0;
}

__attribute__((warn_unused_result)) static inline ProtocolText surface_id(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {protocol->surfaces.ids[slot], protocol->surfaces.id_lengths[slot]};
    return text;
}

__attribute__((warn_unused_result)) static inline bool call_requested(const Protocol *protocol) {
    return protocol->message.kind == message_call_renderer_function;
}

__attribute__((warn_unused_result)) static inline uint32_t call_finish(Protocol *protocol) {
    protocol->message.has_call = true;
    return 0;
}

static inline void call_refuse(Protocol *protocol) {
    protocol->message.answer = protocol->message.answer || !protocol->message.failed;
}

__attribute__((warn_unused_result)) static inline uint32_t function_caller(const Protocol *protocol) {
    return call_requested(protocol) ? catalog_function_agent : catalog_function_renderer;
}

__attribute__((warn_unused_result)) static inline ProtocolText op_text(const Protocol *protocol, uint32_t entry) {
    const RecordsOp *instruction = &protocol->program.ops[entry];
    ProtocolText text = {protocol->program.pool + instruction->offset, instruction->length};
    return text;
}

static inline void catalog_commit(Protocol *protocol) {
    protocol->catalogs.announced |= protocol->message.catalogs_used;
}

__attribute__((warn_unused_result)) static inline const ProtocolCatalog *catalog_table(const Protocol *protocol, uint32_t slot) {
    return slot < protocol->catalogs.count ? protocol->catalogs.table[slot] : NULL;
}

__attribute__((warn_unused_result)) static inline uint32_t catalog_slot(const ProtocolCatalog *catalog, uint32_t first, uint32_t index) {
    uint32_t slot = catalog->properties[first + index].slot;
    return slot < records_accessibility_label ? slot : RECORDS_NONE;
}

__attribute__((warn_unused_result)) static inline const ProtocolCatalog *catalog_names_owner(const ProtocolCatalog *catalog,
                                                                                             const CatalogProperty *property) {
    return (property->flags & catalog_property_basic_names) != 0 ? &protocol_catalog_basic : catalog;
}

__attribute__((warn_unused_result)) static inline bool slot_room(const Protocol *protocol) {
    return protocol->slots.free_head != RECORDS_NONE || protocol->slots.high_water < records_cap_component;
}

static inline void slot_moved(Protocol *protocol, uint32_t owner, uint32_t block) {
    protocol->slots.block[owner] = block;
}

static inline void slot_commit(Protocol *protocol) {
    protocol->slots.fresh = 0;
    arena_commit(&protocol->slots.arena);
}

__attribute__((warn_unused_result)) static inline uint32_t slot_final(const Protocol *protocol, uint32_t slot) {
    return slot < records_cap_component ? protocol->slots.forward[slot] : slot;
}

__attribute__((warn_unused_result)) static inline ProtocolText constant_text(const ConstantTree *tree, uint32_t node) {
    const RecordsOp *instruction = &tree->ops[node];
    ProtocolText text = {tree->program + instruction->offset, instruction->length};
    return text;
}

__attribute__((warn_unused_result)) static inline const char *protocol_version_name(const Protocol *protocol) {
    (void)protocol;
    return "1.0";
}

__attribute__((warn_unused_result)) static inline uint32_t version_find(const ProtocolText *text) {
    return text_is(text, "1.0") ? 0 : RECORDS_NONE;
}

__attribute__((warn_unused_result)) static inline uint32_t version_dispatch(Protocol *protocol) {
    return protocol->message.version == 0 ? commit_version_one(protocol) : RECORDS_NONE;
}

static inline void edges_begin(Protocol *protocol, uint32_t slot) {
    protocol->slots.first_edge[slot] = conv_low_u16(protocol->edges.used);
    protocol->slots.edge_count[slot] = 0;
}

static inline void json_commit(Protocol *protocol, const ProtocolWriter *writer) {
    protocol->json.used += writer->failed ? 0 : writer->used;
}

__attribute__((warn_unused_result)) static inline const char *function_boundary(const Protocol *protocol) {
    return call_requested(protocol) ? "rendererOnly function called by the agent" : "agentOnly function called by the renderer";
}

static inline void catalog_rollback(Protocol *protocol) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    while (catalogs->count > 0 && catalogs->stamp[catalogs->count - 1] == protocol->message.transaction) {
        catalogs->count--;
    }
}

__attribute__((warn_unused_result)) static inline uint32_t unknown_key(Protocol *protocol, ProtocolFrame *frame, const char *message) {
    if (protocol->strict) {
        return protocol_fail(protocol, records_code_validation_failed, message);
    }
    frame->current = slot_skip;
    return 0;
}

static inline void response_open(ProtocolWriter *writer, const ProtocolText *call_id) {
    writer_text(writer, "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"functionCallId\":");
    writer_string(writer, call_id->bytes, call_id->length);
}

__attribute__((warn_unused_result)) static inline uint32_t accessibility_claim(Protocol *protocol) {
    ProtocolComponent *component = &protocol->message.component;
    if (component->accessibility) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate component property");
    }
    component->accessibility = true;
    return 0;
}

__attribute__((warn_unused_result)) static inline uint32_t accessibility_begin(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "@accessibility must be an object");
    }
    (void)frame_push(protocol, context_accessibility, false);
    return 0;
}

__attribute__((warn_unused_result)) static inline bool slot_owns(const Protocol *protocol, uint32_t owner, uint32_t block) {
    return owner < records_cap_component && protocol->slots.surface[owner] != surface_free && protocol->slots.block[owner] == block;
}

__attribute__((warn_unused_result)) static inline bool node_owns(const Protocol *protocol, uint32_t owner, uint32_t block) {
    static const uint32_t value_owner = 0x80000000u;
    uint32_t node = owner & ~value_owner;
    if (node == 0 || node > protocol_node_cap || protocol->data.kind[node] == node_free) {
        return false;
    }
    return (owner & value_owner) != 0 ? protocol->data.value_block[node] == block : protocol->data.key_block[node] == block;
}

static inline void node_moved(Protocol *protocol, uint32_t owner, uint32_t block) {
    static const uint32_t value_owner = 0x80000000u;
    uint32_t node = owner & ~value_owner;
    if ((owner & value_owner) != 0) {
        protocol->data.value_block[node] = block;
    } else {
        protocol->data.key_block[node] = block;
    }
}

__attribute__((warn_unused_result)) static inline bool op_is_string(const Protocol *protocol, uint32_t start, uint32_t end) {
    return start != RECORDS_NONE && end == start + single_value_ops && protocol->program.ops[start + 1].code == records_op_string;
}

static inline void surfaces_open(Protocol *protocol) {
    memset(&protocol->surfaces, 0, sizeof protocol->surfaces);
    memset(&protocol->held, 0, sizeof protocol->held);
    protocol->held.renderer_bytes = records_cap_property_bytes;
    shortage_open(protocol);
}

__attribute__((warn_unused_result)) static inline const uint8_t *arena_text(const ProtocolArena *arena, uint32_t block, uint32_t *length) {
    *length = 0;
    if (block == RECORDS_NONE || block < arena_block_header_bytes) {
        return arena->bytes;
    }
    memcpy(length, arena->bytes + block - arena_block_header_bytes, sizeof *length);
    return arena->bytes + block;
}

__attribute__((warn_unused_result)) static inline ProtocolText node_key(const Protocol *protocol, uint32_t node) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->data.arena, protocol->data.key_block[node], &text.length);
    return text;
}

__attribute__((warn_unused_result)) static inline ProtocolText node_value(const Protocol *protocol, uint32_t node) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->data.arena, protocol->data.value_block[node], &text.length);
    return text;
}

__attribute__((warn_unused_result)) static inline ProtocolText slot_text(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->slots.arena, protocol->slots.block[slot], &text.length);
    return text;
}

__attribute__((warn_unused_result)) static inline bool call_at_root(const Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    return call_requested(protocol) && message->depth > 0 && message->frames[message->depth - 1].context == context_payload;
}

__attribute__((warn_unused_result)) static inline uint32_t response_program(Protocol *protocol, uint32_t slot) {
    protocol->message.has_value = protocol->message.has_value || slot == slot_response_value;
    protocol->message.has_error = protocol->message.has_error || slot == slot_response_error;
    return 0;
}

static inline void calls_release(Protocol *protocol, uint32_t entry) {
    if (entry < protocol_pending_call_cap && protocol->calls.id_lengths[entry] > 0) {
        protocol->calls.id_lengths[entry] = 0;
        protocol->calls.used--;
    }
}

static inline void calls_drop_surface(Protocol *protocol, uint32_t surface) {
    for (uint32_t entry = 0; entry < protocol_pending_call_cap; entry++) {
        if (protocol->calls.surface[entry] == surface) {
            calls_release(protocol, entry);
        }
    }
}

static inline void response_settle(Protocol *protocol) {
    ProtocolText ident = name_text(&protocol->message.call_id);
    calls_release(protocol, calls_find(protocol, &ident));
}

static inline void error_count(Protocol *protocol, bool written) {
    protocol->errors += written ? 1 : 0;
    protocol->refused += written ? 0 : 1;
    protocol->json.left_out = protocol->json.left_out || !written;
}

static inline void message_rollback(Protocol *protocol) {
    outbox_rewind(&protocol->outbox, protocol->outbox.committed);
    slot_rollback(protocol);
    catalog_rollback(protocol);
    node_free_tree(protocol, protocol->message.data_root);
    protocol->message.data_root = 0;
}

__attribute__((warn_unused_result)) static inline uint32_t window_begin(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "juiWindow must be an object");
    }
    protocol->message.has_window = true;
    (void)frame_push(protocol, context_window, false);
    return 0;
}

__attribute__((warn_unused_result)) static inline uint32_t default_catalog(const Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    if (message->kind == message_create_surface) {
        return message->catalog_slot;
    }
    if (message->surface < records_cap_surface && protocol->surfaces.active[message->surface]) {
        return protocol->surfaces.catalog[message->surface];
    }
    return RECORDS_NONE;
}

static inline void outbox_open(ProtocolOutbox *outbox) {
    outbox->drained = 0;
    outbox->committed = 0;
    outbox->used = 0;
    outbox->limit = protocol_record_outbox_bytes;
    outbox->sequence = 1;
    outbox->messages = 0;
    outbox->open = false;
    outbox->failed = false;
}

__attribute__((warn_unused_result)) static inline bool outbox_room_for_message(ProtocolOutbox *outbox) {
    uint32_t waiting = outbox->committed - outbox->drained;
    if (outbox->drained > 0) {
        memmove(outbox_bytes(outbox), outbox_bytes(outbox) + outbox->drained, waiting);
        outbox->drained = 0;
        outbox->committed = waiting;
        outbox->used = waiting;
    }
    return waiting <= protocol_record_reserve_bytes;
}

static inline void catalogs_open(Protocol *protocol, const ProtocolConfig *config) {
    ProtocolCatalogs *catalogs = &protocol->catalogs;
    catalogs->configured = config->catalogs;
    catalogs->configured_count = config->catalogs == NULL ? 0 : config->catalog_count;
    catalogs->count = 0;
    catalogs->announced = 0;
    memset(catalogs->table, 0, sizeof catalogs->table);
    memset(catalogs->stamp, 0, sizeof catalogs->stamp);
    memset(catalogs->name_lengths, 0, sizeof catalogs->name_lengths);
}

__attribute__((warn_unused_result)) static inline bool template_wanted(const ProtocolText *text) {
    for (uint32_t i = 0; i + 1 < text->length; i++) {
        if (text->bytes[i] == '$' && text->bytes[i + 1] == '{') {
            return true;
        }
    }
    return false;
}

__attribute__((warn_unused_result)) static inline uint32_t node_child_at(const Protocol *protocol, uint32_t array, uint32_t index) {
    uint32_t cursor = protocol->data.first_child[array];
    for (uint32_t i = 0; cursor != 0 && i < index; i++) {
        cursor = protocol->data.next_sibling[cursor];
    }
    return cursor;
}

__attribute__((warn_unused_result)) static inline ProtocolText record_key_text(const Protocol *protocol, uint32_t place) {
    RecordsSpan span = {0, 0};
    uint32_t kind = outbox_record_kind(&protocol->outbox, place);
    size_t offset = kind == records_kind_property ? offsetof(RecordsProperty, key_name) : offsetof(RecordsChildren, key_name);
    const uint8_t *record = outbox_view(&protocol->outbox) + place;
    memcpy(&span, record + offset, sizeof span);
    ProtocolText text = {record + span.offset, span.length};
    return text;
}

__attribute__((warn_unused_result)) static inline bool catalog_listed(const ProtocolCatalog *catalog, uint32_t first, uint32_t count,
                                                                      const ProtocolText *text) {
    return catalog_listed_at(catalog, first, count, text) != RECORDS_NONE;
}

__attribute__((warn_unused_result)) static inline uint32_t segment_index(const Protocol *protocol, uint32_t segment, uint32_t *value) {
    return segment_position(protocol, 0, segment, value);
}

__attribute__((warn_unused_result)) static inline uint32_t container_kind_for(const Protocol *protocol, uint32_t segment) {
    return segment_numeric(protocol, segment) ? node_array : node_object;
}

__attribute__((warn_unused_result)) static inline OpMember op_member_last(const RecordsOp *ops, uint32_t object) {
    OpMember member = {object, object, object};
    return op_member_previous(ops, &member);
}

__attribute__((warn_unused_result)) static inline uint32_t component_catalog(const Protocol *protocol) {
    uint32_t slot = protocol->message.component.catalog_slot;
    return slot != RECORDS_NONE ? slot : default_catalog(protocol);
}

#endif

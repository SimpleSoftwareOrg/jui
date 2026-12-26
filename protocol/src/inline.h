#ifndef JUI_PROTOCOL_SRC_INLINE_H
#define JUI_PROTOCOL_SRC_INLINE_H

#include <string.h>

enum { arena_block_header_bytes = 8 };

static inline uint32_t text_size(const char *text) {
    return strlen(text) & UINT32_MAX;
}

static inline ProtocolText name_text(const ProtocolName *name) {
    ProtocolText text = {name->text, name->length};
    return text;
}

static inline uint32_t arena_room(const ProtocolArena *arena) {
    return arena->capacity - arena->used;
}

static inline uint32_t arena_block_bytes(uint32_t length) {
    return arena_block_header_bytes + length;
}

static inline void arena_commit(ProtocolArena *arena) {
    arena->mark = arena->used;
}

static inline uint8_t *outbox_bytes(ProtocolOutbox *outbox) {
    return (uint8_t *)outbox->words;
}

static inline const uint8_t *outbox_view(const ProtocolOutbox *outbox) {
    return (const uint8_t *)outbox->words;
}

static inline void outbox_advance(ProtocolOutbox *outbox, uint32_t length) {
    outbox->used += length;
}

static inline void *outbox_record(ProtocolOutbox *outbox) {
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

static inline uint32_t outbox_record_length(const ProtocolOutbox *outbox, uint32_t position) {
    uint32_t length = 0;
    memcpy(&length, outbox_view(outbox) + position, sizeof length);
    return length;
}

static inline uint32_t outbox_record_kind(const ProtocolOutbox *outbox, uint32_t position) {
    RecordsHeader header = {0, 0, 0, 0};
    memcpy(&header, outbox_view(outbox) + position, sizeof header);
    return header.kind;
}

#endif

#include "protocol_ids.h"

#include "records.h"

enum {
    id_slot_cap = 2048,
    id_arena_capacity = 16384,
    id_slot_empty = 0,
    fnv_offset = 2166136261u,
    fnv_prime = 16777619u,
    type_name_count = 11
};

static const char *const type_names[type_name_count] = {
    "Text", "Row", "Column", "Button", "Card", "Image", "Divider", "CheckBox", "TextField", "List", "Icon",
};

static uint32_t id_slots[id_slot_cap];
static uint32_t id_offsets[record_component_cap];
static uint32_t id_lengths[record_component_cap];
static char id_arena[id_arena_capacity];
static uint32_t arena_used;
static uint32_t id_count;

static uint32_t text_hash(const char *text, uint32_t length) {
    uint32_t hash = fnv_offset;
    for (uint32_t index = 0; index < length; index++) {
        hash = (hash ^ (uint8_t)text[index]) * fnv_prime;
    }
    return hash;
}

static uint32_t texts_equal(const char *left, const char *right, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) {
        if (left[index] != right[index]) {
            return 0;
        }
    }
    return 1;
}

static uint32_t id_matches(uint32_t index, const char *text, uint32_t length) {
    return id_lengths[index] == length && texts_equal(id_arena + id_offsets[index], text, length);
}

static uint32_t id_store(uint32_t slot, const char *text, uint32_t length) {
    if (id_count == record_component_cap || length > id_arena_capacity - arena_used) {
        return record_component_cap;
    }
    __builtin_memcpy(id_arena + arena_used, text, length);
    id_offsets[id_count] = arena_used;
    id_lengths[id_count] = length;
    arena_used += length;
    id_slots[slot] = id_count + 1;
    return id_count++;
}

uint32_t protocol_id_intern(const char *text, uint32_t length) {
    uint32_t slot = text_hash(text, length) & (id_slot_cap - 1);
    while (id_slots[slot] != id_slot_empty) {
        if (id_matches(id_slots[slot] - 1, text, length)) {
            return id_slots[slot] - 1;
        }
        slot = (slot + 1) & (id_slot_cap - 1);
    }
    return id_store(slot, text, length);
}

const char *protocol_id_text(uint32_t index, uint32_t *length) {
    if (index >= id_count) {
        *length = 0;
        return id_arena;
    }
    *length = id_lengths[index];
    return id_arena + id_offsets[index];
}

uint32_t protocol_id_count(void) {
    return id_count;
}

static uint32_t name_equals(const char *name, const char *text, uint32_t length) {
    uint32_t index = 0;
    while (index < length && name[index] != 0 && name[index] == text[index]) {
        index++;
    }
    return index == length && name[index] == 0;
}

uint32_t protocol_type_lookup(const char *text, uint32_t length) {
    for (uint32_t index = 0; index < type_name_count; index++) {
        if (name_equals(type_names[index], text, length)) {
            return index + 1;
        }
    }
    return 0;
}

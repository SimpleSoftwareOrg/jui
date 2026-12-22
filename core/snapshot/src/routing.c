#include "internal.h"

#include <string.h>

typedef struct {
    uint64_t key;
    uint32_t index;
    uint32_t surface;
    uint32_t scope;
    uint32_t state;
    uint32_t serial;
    uint32_t age;
    uint32_t activated;
    uint32_t program_length;
    uint32_t value_length;
    uint32_t reserved;
} SavedEntry;

typedef struct {
    uint32_t entries;
    uint32_t error_used;
    uint32_t serial_next;
    uint32_t scope_next;
    uint32_t clock_now;
} SavedBook;

enum {
    saved_entry_bytes = sizeof(SavedEntry),
    saved_book_bytes = sizeof(SavedBook),
    saved_error_bytes = sizeof(JuiRouteError)
};

static bool saved(const JuiRouteEntry *entry) {
    return entry->serial != 0;
}

static uint32_t saved_count(const JuiRouteBook *book) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        count += saved(&book->entries[i]) ? 1 : 0;
    }
    return count;
}

uint32_t snapshot_routing_size(const JuiRouteBook *book) {
    uint32_t size = saved_book_bytes + book->error_used * saved_error_bytes;
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        const JuiRouteEntry *entry = &book->entries[i];
        size += saved(entry) ? saved_entry_bytes + entry->program_length + entry->value_length : 0;
    }
    return size;
}

static void put_entry(Sink *sink, const JuiRouteEntry *entry, uint32_t index) {
    SavedEntry head = {entry->key, index, entry->surface, entry->scope, entry->state, entry->serial, entry->age,
                       entry->activated ? 1 : 0, entry->program_length, entry->value_length, 0};
    jui_replay_put(sink->replay, &head, sizeof head);
    jui_replay_put(sink->replay, entry->program, entry->program_length);
    jui_replay_put(sink->replay, entry->value, entry->value_length);
}

void snapshot_routing(Sink *sink, const JuiRouteBook *book) {
    SavedBook head = {saved_count(book), book->error_used, book->serial_next, book->scope_next, book->clock_now};
    jui_replay_put(sink->replay, &head, sizeof head);
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        if (saved(&book->entries[i])) {
            put_entry(sink, &book->entries[i], i);
        }
    }
    jui_replay_put(sink->replay, book->errors, book->error_used * saved_error_bytes);
}

static void entry_from(JuiRouteEntry *entry, const SavedEntry *head) {
    entry->key = head->key;
    entry->surface = head->surface;
    entry->scope = head->scope;
    entry->state = head->state;
    entry->serial = head->serial;
    entry->age = head->age;
    entry->activated = head->activated != 0;
    entry->program_length = head->program_length;
    entry->value_length = head->value_length;
}

static uint32_t restore_entry(JuiRouteBook *book, JuiBytes rest) {
    SavedEntry head;
    if (rest.length < saved_entry_bytes) {
        return 0;
    }
    memcpy(&head, rest.bytes, sizeof head);
    bool fits = head.program_length <= jui_route_program_bytes && head.value_length <= jui_route_value_bytes;
    uint32_t size = fits ? saved_entry_bytes + head.program_length + head.value_length : 0;
    if (!fits || head.index >= jui_route_call_cap || rest.length < size) {
        return 0;
    }
    JuiRouteEntry *entry = &book->entries[head.index];
    entry_from(entry, &head);
    memcpy(entry->program, rest.bytes + saved_entry_bytes, head.program_length);
    memcpy(entry->value, rest.bytes + saved_entry_bytes + head.program_length, head.value_length);
    return size;
}

static bool restore_entries(JuiRouteBook *book, uint32_t count, JuiBytes bytes, uint32_t *used) {
    for (uint32_t i = 0; i < count && *used <= bytes.length; i++) {
        uint32_t step = restore_entry(book, (JuiBytes){bytes.bytes + *used, bytes.length - *used});
        *used = step == 0 ? bytes.length + 1 : *used + step;
    }
    return *used <= bytes.length;
}

static bool restore_errors(JuiRouteBook *book, JuiBytes bytes, uint32_t used) {
    if (book->error_used > jui_route_error_cap || bytes.length - used != book->error_used * saved_error_bytes) {
        return false;
    }
    memcpy(book->errors, bytes.bytes + used, book->error_used * saved_error_bytes);
    return true;
}

bool snapshot_routing_restore(JuiRouting *routing, JuiBytes bytes) {
    JuiRouteBook *book = &routing->book;
    SavedBook head;
    uint32_t used = saved_book_bytes;
    jui_eval_route_reset(routing);
    if (bytes.length < saved_book_bytes) {
        return false;
    }
    memcpy(&head, bytes.bytes, sizeof head);
    book->error_used = head.error_used;
    book->serial_next = head.serial_next;
    book->scope_next = head.scope_next;
    book->clock_now = head.clock_now;
    bool whole = head.entries <= jui_route_call_cap && restore_entries(book, head.entries, bytes, &used);
    if (whole && restore_errors(book, bytes, used) && jui_eval_route_valid(routing)) {
        return true;
    }
    jui_eval_route_reset(routing);
    return false;
}

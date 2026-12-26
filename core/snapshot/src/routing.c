#include "internal.h"

#include <string.h>

enum {
    saved_entry_bytes = sizeof(SnapshotRoute),
    saved_book_bytes = sizeof(SnapshotRoutes),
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
        size += saved(entry) ? saved_entry_bytes + entry->value_length : 0;
    }
    return size;
}

static void put_entry(Sink *sink, const JuiRouteEntry *entry, uint32_t index) {
    jui_replay_put(sink->replay, &index, sizeof index);
    jui_replay_put(sink->replay, entry, offsetof(JuiRouteEntry, program));
    jui_replay_put(sink->replay, entry->value, entry->value_length);
}

void snapshot_routing(Sink *sink, const JuiRouteBook *book) {
    SnapshotRoutes head = {saved_count(book), book->error_used, book->serial_next, book->scope_next, book->clock_now};
    jui_replay_put(sink->replay, &head, sizeof head);
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        if (saved(&book->entries[i])) {
            put_entry(sink, &book->entries[i], i);
        }
    }
    jui_replay_put(sink->replay, book->errors, book->error_used * saved_error_bytes);
}

static uint32_t restore_entry(JuiRouteBook *book, JuiBytes rest) {
    SnapshotRoute head;
    if (rest.length < saved_entry_bytes) {
        return 0;
    }
    memcpy(&head, rest.bytes, sizeof head);
    if (head.index >= jui_route_call_cap) {
        return 0;
    }
    JuiRouteEntry *entry = &book->entries[head.index];
    memcpy(entry, head.entry, sizeof head.entry);
    entry->program_length = 0;
    if (entry->value_length > jui_route_value_bytes || rest.length < saved_entry_bytes + entry->value_length) {
        entry->value_length = 0;
        return 0;
    }
    memcpy(entry->value, rest.bytes + saved_entry_bytes, entry->value_length);
    return saved_entry_bytes + entry->value_length;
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
    SnapshotRoutes head;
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

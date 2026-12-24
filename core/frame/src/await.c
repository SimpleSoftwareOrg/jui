#include "context.h"

#include <string.h>

static const uint32_t longest = 10000;
static const uint32_t shortest = 1000;

static JuiAwait *await_of(uint32_t node) {
    JuiEngine *engine = context_engine();
    for (uint32_t i = 0; i < engine->awaits.count; i++) {
        JuiAwait *entry = &engine->awaits.entries[i];
        if (entry->row == engine->frame.row[node] && entry->item == engine->frame.item[node]) {
            return entry;
        }
    }
    return 0;
}

static void drop(JuiAwaits *awaits, JuiAwait *entry) {
    awaits->count--;
    memmove(entry, entry + 1, (size_t)(awaits->entries + awaits->count - entry) * sizeof *entry);
}

static JuiAwait *await_add(uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiAwaits *awaits = &engine->awaits;
    if (awaits->count == jui_await_cap) {
        drop(awaits, awaits->entries);
    }
    JuiAwait *entry = &awaits->entries[awaits->count++];
    entry->row = engine->frame.row[node];
    entry->item = engine->frame.item[node];
    return entry;
}

void sdk_await(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    JuiAwait *entry = await_of(node);
    entry = entry != 0 ? entry : await_add(node);
    JuiBytes path = {0, 0};
    bool bound = context_slot_path(node, slot, &path) && path.length <= jui_await_path_bytes;
    entry->surface = jui_component_surface(&context_engine()->tables, entry->row);
    entry->length = bound ? path.length : 0;
    entry->started = 0;
    entry->written = 0;
    if (entry->length > 0) {
        memcpy(entry->path, path.bytes, path.length);
    }
}

static uint32_t allowed(const JuiAwait *entry) {
    if (entry->written == 0) {
        return longest;
    }
    return entry->length == 0 ? shortest : 0;
}

uint32_t sdk_awaiting(SdkNode node) {
    JuiAwait *entry = context_node(node) ? await_of(node) : 0;
    if (entry == 0) {
        return 0;
    }
    uint32_t now = sdk_now_ms();
    entry->since = entry->started != 0 ? entry->since : now;
    entry->started = 1;
    uint32_t age = now - entry->since;
    if (age >= allowed(entry)) {
        drop(&context_engine()->awaits, entry);
        return 0;
    }
    sdk_wake_after(node, allowed(entry) - age + 1);
    return 1;
}

static bool covers(JuiBytes outer, JuiBytes inner) {
    bool prefix = inner.length >= outer.length && (outer.length == 0 || memcmp(outer.bytes, inner.bytes, outer.length) == 0);
    return prefix && (inner.length == outer.length || outer.length <= 1 || inner.bytes[outer.length] == '/');
}

static JuiBytes written_path(const void *view, uint32_t kind) {
    if (kind == records_kind_data_write) {
        const RecordsDataWrite *write = view;
        return (JuiBytes){records_span_bytes(&write->header, write->path), write->path.length};
    }
    const RecordsDataDelete *removal = view;
    return (JuiBytes){records_span_bytes(&removal->header, removal->path), removal->path.length};
}

static bool touches(const JuiAwait *entry, const void *view, uint32_t kind) {
    if (entry->length == 0) {
        return true;
    }
    if (kind != records_kind_data_write && kind != records_kind_data_delete) {
        return false;
    }
    JuiBytes written = written_path(view, kind);
    JuiBytes awaited = {entry->path, entry->length};
    return covers(written, awaited) || covers(awaited, written);
}

static bool speaks(uint32_t kind) {
    return kind == records_kind_data_write || kind == records_kind_data_delete || kind == records_kind_component ||
           kind == records_kind_property || kind == records_kind_children;
}

void jui_frame_awaits_written(JuiEngine *engine, const void *view, uint32_t kind) {
    if (!speaks(kind)) {
        return;
    }
    const RecordsDataDelete *record = view;
    for (uint32_t i = 0; i < engine->awaits.count; i++) {
        JuiAwait *entry = &engine->awaits.entries[i];
        if (entry->surface == record->surface && touches(entry, view, kind)) {
            entry->written = 1;
        }
    }
}

void jui_frame_awaits_forget(JuiEngine *engine, uint32_t surface) {
    uint32_t i = 0;
    while (i < engine->awaits.count) {
        if (engine->awaits.entries[i].surface == surface) {
            drop(&engine->awaits, &engine->awaits.entries[i]);
        } else {
            i++;
        }
    }
}

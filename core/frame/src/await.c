#include "context.h"

#include <string.h>

enum {
    await_longest_ms = 10000,
    await_shortest_ms = 1000,
    await_started = 1,
    await_written = 2
};

_Static_assert(records_kind_data_delete - records_kind_component == 4 && records_kind_data_write == records_kind_data_delete - 1,
               "surface write record kinds are contiguous");
_Static_assert(jui_await_path_bytes <= UINT8_MAX, "await path length fits in a byte");

static JuiAwait *await_of(uint32_t node) {
    JuiEngine *engine = context_engine();
    uint32_t component = jui_component_slot_id(&engine->tables, engine->frame.row[node]);
    uint32_t item = engine->frame.item[node];
    for (uint32_t i = 0; i < engine->awaits.count; i++) {
        JuiAwait *entry = &engine->awaits.entries[i];
        if (entry->component == component && entry->item == item) {
            return entry;
        }
    }
    return 0;
}

static void drop(JuiAwaits *awaits, JuiAwait *entry) {
    awaits->count--;
    memmove(entry, entry + 1, (size_t)(awaits->entries + awaits->count - entry) * sizeof *entry);
}

static JuiAwait *await_add(void) {
    JuiAwaits *awaits = &context_engine()->awaits;
    if (awaits->count == jui_await_cap) {
        drop(awaits, awaits->entries);
    }
    return &awaits->entries[awaits->count++];
}

void sdk_await(SdkNode node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    bool allowed = context_node(node) && engine->awaits.sent_node == node + 1;
    engine->awaits.sent_node = 0;
    if (!allowed) {
        return;
    }
    JuiAwait *entry = await_of(node);
    entry = entry != 0 ? entry : await_add();
    memset(entry, 0, sizeof *entry);
    entry->component = jui_component_slot_id(&engine->tables, engine->frame.row[node]);
    entry->item = engine->frame.item[node];
    JuiBytes path = {0, 0};
    if (context_slot_path(node, slot, &path) && path.length > 0 && path.length <= jui_await_path_bytes) {
        entry->length = path.length & UINT8_MAX;
        memcpy(entry->path, path.bytes, path.length);
    }
}

uint32_t sdk_awaiting(SdkNode node) {
    JuiAwait *entry = context_node(node) ? await_of(node) : 0;
    if (entry == 0) {
        return 0;
    }
    uint32_t now = sdk_now_ms();
    if ((entry->flags & await_started) == 0) {
        entry->since = now;
        entry->flags |= await_started;
    }
    uint32_t age = now - entry->since;
    uint32_t limit = (entry->flags & await_written) == 0 ? await_longest_ms : (entry->length == 0 ? await_shortest_ms : 0);
    if (age >= limit) {
        drop(&context_engine()->awaits, entry);
        return 0;
    }
    sdk_wake_after(node, limit - age + 1);
    return 1;
}

static bool path_matches(const JuiAwait *entry, const void *view, uint32_t kind) {
    if (entry->length == 0) {
        return true;
    }
    if (kind < records_kind_data_write) {
        return false;
    }
    const RecordsDataWrite *write = view;
    const RecordsDataDelete *removal = view;
    RecordsSpan span = kind == records_kind_data_write ? write->path : removal->path;
    JuiBytes written = {records_span_bytes(&removal->header, span), span.length};
    return jui_data_paths_related(written, (JuiBytes){entry->path, entry->length});
}

void jui_frame_awaits_written(JuiEngine *engine, const void *view, uint32_t kind) {
    if (kind - records_kind_component > records_kind_data_delete - records_kind_component) {
        return;
    }
    const RecordsDataDelete *record = view;
    uint32_t surface = record->surface;
    uint32_t count = engine->awaits.count;
    for (uint32_t i = 0; i < count; i++) {
        JuiAwait *entry = &engine->awaits.entries[i];
        uint32_t row = jui_component_row(&engine->tables, entry->component);
        if (row != jui_row_none && jui_component_surface(&engine->tables, row) == surface && path_matches(entry, view, kind)) {
            entry->flags |= await_written;
        }
    }
}

static bool slot_replaced(const JuiTables *tables, uint32_t row, const JuiDefinition *definition) {
    uint32_t type = (tables->catalog[row] ^ definition->catalog) | (tables->kind[row] ^ definition->kind);
    uint32_t place = (tables->surface[row] ^ definition->surface) | (tables->id_hash[row] ^ definition->id_hash);
    return (type | place) != 0;
}

void jui_frame_awaits_forget(JuiEngine *engine, uint32_t surface, uint32_t component) {
    JuiAwaits *awaits = &engine->awaits;
    for (uint32_t i = 0; i < awaits->count;) {
        uint32_t slot = awaits->entries[i].component;
        uint32_t row = jui_component_row(&engine->tables, slot);
        bool gone = component == jui_row_none ? row == jui_row_none || jui_component_surface(&engine->tables, row) == surface
                                              : slot == component;
        if (gone) {
            drop(awaits, &awaits->entries[i]);
        } else {
            i++;
        }
    }
}

__attribute__((minsize)) void jui_frame_awaits_moved(JuiEngine *engine, const JuiDefinition *definition) {
    if (engine->awaits.count == 0 || !jui_surface_live(&engine->tables, definition->surface)) {
        return;
    }
    uint32_t row = jui_component_row(&engine->tables, definition->slot);
    if (row != jui_row_none && slot_replaced(&engine->tables, row, definition)) {
        jui_frame_awaits_forget(engine, 0, definition->slot);
    }
}

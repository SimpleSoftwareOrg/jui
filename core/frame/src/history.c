#include "history.h"

#include "edit.h"

#include <string.h>

static JuiHistory *history(void) {
    return &context_engine()->history;
}

static uint32_t value_of(JuiKind kind) {
    switch (kind) {
    case jui_kind_bool: return records_value_boolean;
    case jui_kind_number: return records_value_number;
    case jui_kind_string: return records_value_string;
    default: return records_value_null;
    }
}

double history_number(const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    if (kind == jui_kind_number) {
        return jui_number_to_double(jui_data_number(data, node));
    }
    return kind == jui_kind_bool && jui_data_flag(data, node) ? 1 : 0;
}

static bool put_delete(RecordsWriter *writer, uint32_t surface, JuiBytes path) {
    RecordsDataDelete *record = records_writer_start(writer, records_kind_data_delete, context_engine()->input_cause);
    if (record == 0) {
        return false;
    }
    record->surface = surface;
    record->path = records_writer_tail(writer, path.bytes, path.length);
    return records_writer_finish(writer) > 0;
}

__attribute__((minsize)) bool history_put(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t node) {
    const JuiData *data = &context_engine()->data;
    RecordsDataWrite *record = records_writer_start(writer, records_kind_data_write, context_engine()->input_cause);
    if (record == 0) {
        return false;
    }
    JuiKind kind = jui_data_kind(data, node);
    JuiBytes text = kind == jui_kind_string ? jui_data_text(data, node) : (JuiBytes){0, 0};
    record->surface = surface;
    record->value = value_of(kind);
    record->number = history_number(data, node);
    record->path = records_writer_tail(writer, path.bytes, path.length);
    record->text = records_writer_tail(writer, text.bytes, text.length);
    return records_writer_finish(writer) > 0;
}

__attribute__((minsize)) static bool put_before(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t flags) {
    const JuiData *data = &context_engine()->data;
    uint32_t root = jui_data_root(data, surface);
    uint32_t node = root == jui_data_none ? jui_data_none : jui_data_find(data, root, path);
    JuiKind kind = node == jui_data_none ? jui_kind_absent : jui_data_kind(data, node);
    if (kind == jui_kind_object || kind == jui_kind_array) {
        return false;
    }
    if (kind == jui_kind_absent) {
        return put_delete(writer, surface, path);
    }
    uint32_t start = writer->used;
    bool wrote = history_put(writer, surface, path, node);
    if (wrote && flags != 0) {
        RecordsDataWrite *write = (void *)(writer->buffer + start);
        write->flags = flags;
    }
    return wrote;
}

_Static_assert(sizeof(RecordsSpan) == sizeof(uint64_t), "RecordsSpan packs into uint64_t");

__attribute__((noinline, minsize)) static uint64_t path_span_bits(const uint8_t *bytes) {
    const RecordsDataDelete *erase = (const void *)bytes;
    const RecordsDataWrite *write = (const void *)bytes;
    RecordsSpan span = erase->header.kind == records_kind_data_delete ? erase->path : write->path;
    uint64_t bits = 0;
    memcpy(&bits, &span, sizeof bits);
    return bits;
}

static JuiBytes path_of(const uint8_t *bytes) {
    uint64_t bits = path_span_bits(bytes);
    RecordsSpan span;
    memcpy(&span, &bits, sizeof span);
    return (JuiBytes){bytes + span.offset, span.length};
}

static bool befores(RecordsWriter *writer, const LocalBatch *batch) {
    const uint8_t *local = context_engine()->local;
    uint32_t offset = 0;
    while (offset < batch->writer.used) {
        const RecordsDataDelete *erase = (const void *)(local + offset);
        uint32_t flags = erase->header.kind == records_kind_data_delete ? erase->flags : 0;
        if (!put_before(writer, batch->surface, path_of(local + offset), flags)) {
            return false;
        }
        offset += erase->header.length;
    }
    return !writer->failed;
}

static bool write_change(JuiHistory *line, const LocalBatch *batch) {
    RecordsWriter writer;
    records_writer_open(&writer, line->bytes + line->used, jui_history_bytes - line->used, 0);
    if (!befores(&writer, batch) || writer.used + batch->writer.used > jui_history_bytes - line->used) {
        return false;
    }
    memcpy(line->bytes + line->used + writer.used, context_engine()->local, batch->writer.used);
    JuiChange change = {line->used, writer.used, batch->writer.used, line->hint, context_engine()->input_cause};
    line->changes[line->count] = change;
    line->count++;
    line->done = line->count;
    line->used += writer.used + batch->writer.used;
    return true;
}

static void drop_oldest(JuiHistory *line) {
    uint32_t shift = line->count > 1 ? line->changes[1].start : line->used;
    memmove(line->bytes, line->bytes + shift, line->used - shift);
    for (uint32_t index = 1; index < line->count; index++) {
        line->changes[index - 1] = line->changes[index];
        line->changes[index - 1].start -= shift;
    }
    line->count--;
    line->done = line->count;
    line->used -= shift;
}

static bool append(JuiHistory *line, const LocalBatch *batch) {
    while (line->count == jui_history_cap || !write_change(line, batch)) {
        if (line->count == 0) {
            return false;
        }
        drop_oldest(line);
    }
    return true;
}

static bool same_path(const JuiHistory *line, const JuiChange *last) {
    JuiBytes earlier = path_of(line->bytes + last->start + last->before);
    JuiBytes now = path_of(context_engine()->local);
    return earlier.length == now.length && memcmp(earlier.bytes, now.bytes, now.length) == 0;
}

static bool continues(const JuiHistory *line, const JuiChange *last) {
    uint32_t cause = context_engine()->input_cause;
    bool typed = line->hint != jui_change_other && last->kind == line->hint && line->hint_caret == line->caret && line->hint_caret != history_none;
    return typed || (cause != 0 && last->cause == cause);
}

static void drop_unchanged(JuiHistory *line) {
    const JuiChange *last = &line->changes[line->done - 1];
    const uint8_t *before = line->bytes + last->start;
    uint32_t header = sizeof(RecordsHeader);
    if (last->after == last->before && memcmp(before + header, before + last->before + header, last->before - header) == 0) {
        line->used = last->start;
        line->done--;
        line->count = line->done;
        if (line->done > 0) {
            line->changes[line->done - 1].kind = jui_change_other;
        }
    }
}

__attribute__((noinline, minsize)) static bool has_delete(const uint8_t *bytes, uint32_t length) {
    for (uint32_t offset = 0; offset < length;) {
        const RecordsHeader *header = (const void *)(bytes + offset);
        if (header->kind == records_kind_data_delete) {
            return true;
        }
        offset += header->length;
    }
    return false;
}

static bool coalesce(JuiHistory *line, const LocalBatch *batch) {
    JuiChange *last = line->done > 0 ? &line->changes[line->done - 1] : 0;
    if (last == 0 || !continues(line, last) || !same_path(line, last) ||
        has_delete(line->bytes + last->start + last->before, last->after) ||
        has_delete(context_engine()->local, batch->writer.used) ||
        last->start + last->before + batch->writer.used > jui_history_bytes) {
        return false;
    }
    memcpy(line->bytes + last->start + last->before, context_engine()->local, batch->writer.used);
    last->after = batch->writer.used;
    last->cause = context_engine()->input_cause;
    line->used = last->start + last->before + last->after;
    drop_unchanged(line);
    return true;
}

static void truncate(JuiHistory *line) {
    line->count = line->done;
    line->used = line->done > 0 ? line->changes[line->done - 1].start + line->changes[line->done - 1].before + line->changes[line->done - 1].after : 0;
}

__attribute__((minsize)) void history_record(const LocalBatch *batch) {
    JuiHistory *line = history();
    if (batch->writer.failed || batch->writer.used == 0) {
        return;
    }
    if (line->surface != batch->surface || line->count == 0) {
        jui_frame_history_forget(context_engine(), line->surface);
        line->surface = batch->surface;
    }
    truncate(line);
    if (!coalesce(line, batch) && !append(line, batch)) {
        jui_frame_history_forget(context_engine(), line->surface);
    }
    line->hint = jui_change_other;
    line->caret = history_none;
}

static bool within(JuiBytes outer, JuiBytes inner) {
    bool prefix = inner.length >= outer.length && memcmp(outer.bytes, inner.bytes, outer.length) == 0;
    return prefix && (inner.length == outer.length || inner.bytes[outer.length] == '/');
}

static bool run_touches(const uint8_t *bytes, uint32_t length, JuiBytes path) {
    uint32_t offset = 0;
    while (offset < length) {
        const RecordsHeader *header = (const void *)(bytes + offset);
        JuiBytes other = path_of(bytes + offset);
        if (within(path, other) || within(other, path)) {
            return true;
        }
        offset += header->length;
    }
    return false;
}

static bool touches(const JuiHistory *line, const LocalBatch *batch) {
    JuiBytes path = path_of(context_engine()->local);
    bool found = false;
    for (uint32_t i = 0; i < line->count && line->surface == batch->surface; i++) {
        const JuiChange *change = &line->changes[i];
        found = found || run_touches(line->bytes + change->start + change->before, change->after, path);
    }
    return found;
}

void history_pass_masked(const LocalBatch *batch) {
    JuiHistory *line = history();
    if (batch->writer.failed || batch->writer.used == 0) {
        return;
    }
    if (touches(line, batch)) {
        jui_frame_history_forget(context_engine(), line->surface);
        memset(line->bytes, 0, sizeof line->bytes);
    } else if (line->surface == batch->surface) {
        truncate(line);
    }
    line->hint = jui_change_other;
    line->caret = history_none;
}

void history_hint(uint32_t kind, uint32_t caret) {
    history()->hint = kind;
    history()->hint_caret = caret;
}

void history_caret(uint32_t caret) {
    history()->caret = caret;
}

__attribute__((minsize)) void history_replay(JuiEngine *engine, const uint8_t *bytes, uint32_t length, bool count_refused) {
    for (uint32_t offset = 0; offset + sizeof(RecordsHeader) <= length;) {
        const RecordsHeader *header = (const void *)(bytes + offset);
        JuiApplyStatus status;
        if (header->kind == records_kind_data_delete) {
            status = jui_frame_data_delete(engine, (const void *)header);
        } else {
            const RecordsDataWrite *write = (const void *)header;
            (void)jui_frame_typed(engine, write, true);
            status = jui_frame_data_write(engine, write);
        }
        if (count_refused && status != jui_apply_ok) {
            engine->frame.refused++;
        }
        offset += header->length;
    }
}

static void replay_change(JuiEngine *engine, uint32_t start, uint32_t length) {
    jui_frame_enter(engine);
    Edit edit;
    bool editing = edit_open(&edit);
    history_replay(engine, engine->history.bytes + start, length, false);
    if (editing) {
        edit_follow(&edit);
    }
    engine->focus.compose_start = 0;
    engine->focus.compose_end = 0;
    engine->history.caret = history_none;
}

bool jui_frame_undo(JuiEngine *engine, uint32_t surface) {
    JuiHistory *line = &engine->history;
    if (line->done == 0 || line->surface != surface) {
        return false;
    }
    line->done--;
    replay_change(engine, line->changes[line->done].start, line->changes[line->done].before);
    return true;
}

bool jui_frame_redo(JuiEngine *engine, uint32_t surface) {
    JuiHistory *line = &engine->history;
    if (line->done == line->count || line->surface != surface) {
        return false;
    }
    const JuiChange *change = &line->changes[line->done++];
    replay_change(engine, change->start + change->before, change->after);
    return true;
}

void jui_frame_history_forget(JuiEngine *engine, uint32_t surface) {
    JuiHistory *line = &engine->history;
    if (surface == line->surface) {
        line->count = 0;
        line->done = 0;
        line->used = 0;
        line->caret = history_none;
    }
}

uint32_t jui_frame_history_state(const JuiEngine *engine, uint32_t surface) {
    const JuiHistory *line = &engine->history;
    if (surface != line->surface) {
        return 0;
    }
    return (line->done > 0 ? jui_history_can_undo : 0) | (line->done < line->count ? jui_history_can_redo : 0);
}

static uint32_t surface_of(SdkNode node) {
    if (!context_node(node)) {
        return history_none;
    }
    JuiEngine *engine = context_engine();
    return jui_component_surface(&engine->tables, engine->frame.row[node]);
}

void sdk_history_step(SdkNode node) {
    JuiHistory *line = context_node(node) ? history() : 0;
    if (line != 0 && line->done > 0) {
        line->changes[line->done - 1].kind = jui_change_other;
        line->changes[line->done - 1].cause = 0;
    }
}

void sdk_history_quiet(SdkNode node) {
    if (context_node(node)) {
        context_engine()->history_quiet = true;
    }
}

uint32_t sdk_undo(SdkNode node) {
    return jui_frame_undo(context_engine(), surface_of(node)) ? 1 : 0;
}

uint32_t sdk_redo(SdkNode node) {
    return jui_frame_redo(context_engine(), surface_of(node)) ? 1 : 0;
}

uint32_t sdk_history(SdkNode node) {
    return jui_frame_history_state(context_engine(), surface_of(node));
}

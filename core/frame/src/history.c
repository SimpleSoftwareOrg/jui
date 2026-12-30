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

__attribute__((minsize)) double history_number(const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    if (kind == jui_kind_number) {
        return jui_number_to_double(jui_data_number(data, node));
    }
    return kind == jui_kind_bool && jui_data_flag(data, node) ? 1 : 0;
}

__attribute__((minsize)) static void fill_write(RecordsWriter *writer, RecordsDataWrite *write, RecordsSpan path, uint32_t node) {
    const JuiData *data = &context_engine()->data;
    JuiKind kind = jui_data_kind(data, node);
    JuiBytes text = kind == jui_kind_string ? jui_data_text(data, node) : (JuiBytes){0, 0};
    write->value = value_of(kind);
    write->number = history_number(data, node);
    write->path = path;
    write->text = records_writer_tail(writer, text.bytes, text.length);
}

__attribute__((minsize)) static bool put_record(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t node) {
    bool absent = node == jui_data_none;
    void *raw = records_writer_start(writer, absent ? records_kind_data_delete : records_kind_data_write, context_engine()->input_cause);
    if (raw == 0) {
        return false;
    }
    RecordsSpan span = records_writer_tail(writer, path.bytes, path.length);
    if (absent) {
        RecordsDataDelete *erase = raw;
        erase->surface = surface;
        erase->path = span;
    } else {
        RecordsDataWrite *write = raw;
        write->surface = surface;
        fill_write(writer, write, span, node);
    }
    return records_writer_finish(writer) > 0;
}

__attribute__((minsize)) bool history_put(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t node) {
    return put_record(writer, surface, path, node);
}

__attribute__((minsize)) static bool put_before(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t flags) {
    const JuiData *data = &context_engine()->data;
    uint32_t root = jui_data_root(data, surface);
    uint32_t node = root == jui_data_none ? jui_data_none : jui_data_find(data, root, path);
    JuiKind kind = node == jui_data_none ? jui_kind_absent : jui_data_kind(data, node);
    if (kind == jui_kind_object || kind == jui_kind_array) {
        return false;
    }
    uint32_t start = writer->used;
    bool wrote = put_record(writer, surface, path, node);
    if (wrote && flags != 0 && kind != jui_kind_absent) {
        RecordsDataWrite *write = (void *)(writer->buffer + start);
        write->flags = flags;
    }
    return wrote;
}

__attribute__((noinline, minsize)) static JuiBytes path_of(const uint8_t *bytes) {
    const RecordsDataDelete *erase = (const void *)bytes;
    const RecordsDataWrite *write = (const void *)bytes;
    RecordsSpan span = erase->header.kind == records_kind_data_delete ? erase->path : write->path;
    return (JuiBytes){bytes + span.offset, span.length};
}

__attribute__((minsize)) static bool befores(const JuiEngine *engine, RecordsWriter *writer, const LocalBatch *batch) {
    const uint8_t *local = engine->local;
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

__attribute__((minsize)) static void drop_oldest(JuiHistory *line) {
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

__attribute__((noinline, minsize)) static void reverse_bytes(uint8_t *left, uint8_t *right) {
    while (left + 1 < right) {
        right--;
        uint8_t held = *left;
        *left = *right;
        *right = held;
        left++;
    }
}

__attribute__((minsize)) static uint32_t fit_before(const JuiEngine *engine, JuiHistory *line, const LocalBatch *batch, bool joins) {
    RecordsWriter writer;
    for (;;) {
        uint32_t free = jui_history_bytes - line->used;
        records_writer_open(&writer, line->bytes + line->used, free, 0);
        if ((joins || line->count < jui_history_cap) && befores(engine, &writer, batch) && writer.used + batch->writer.used <= free) {
            return writer.used;
        }
        if (line->count <= (joins ? 1u : 0u)) {
            return history_none;
        }
        drop_oldest(line);
    }
}

__attribute__((minsize)) static void place_change(JuiHistory *line, uint32_t before, uint32_t after, uint32_t cause) {
    if (cause == history_none) {
        JuiChange *last = &line->changes[line->done - 1];
        uint8_t *start = line->bytes + last->start;
        uint8_t *split = line->bytes + line->used;
        reverse_bytes(start, split);
        reverse_bytes(split, split + before);
        reverse_bytes(start, split + before);
        last->before += before;
        last->after += after;
        last->kind = jui_change_other;
        last->cause = ~context_engine()->input_cause;
        return;
    }
    JuiChange *slot = &line->changes[line->count];
    *slot = (JuiChange){line->used, before, after, line->hint, cause};
    line->count++;
    line->done = line->count;
}

static bool coalesce(JuiEngine *engine, JuiHistory *line, const LocalBatch *batch);

static bool causes(const JuiChange *change, uint32_t cause) {
    return change->cause == cause || change->cause == ~cause;
}

__attribute__((minsize)) static bool store_change(JuiEngine *engine, JuiHistory *line, const LocalBatch *batch) {
    uint32_t cause = engine->input_cause;
    bool joins = batch->mode == context_history_join && cause != 0;
    if (joins && engine->history_dropped == cause) {
        return true;
    }
    joins = joins && line->done > 0 && causes(&line->changes[line->done - 1], cause);
    if (!joins && coalesce(engine, line, batch)) {
        return true;
    }
    uint32_t before = fit_before(engine, line, batch, joins);
    if (before == history_none) {
        return false;
    }
    uint32_t after = batch->writer.used;
    place_change(line, before, after, joins ? history_none : cause);
    memcpy(line->bytes + line->used + before, engine->local, after);
    line->used += before + after;
    return true;
}

__attribute__((minsize)) static bool same_path(const JuiEngine *engine, const JuiHistory *line, const JuiChange *last) {
    JuiBytes earlier = path_of(line->bytes + last->start + last->before);
    JuiBytes now = path_of(engine->local);
    return earlier.length == now.length && memcmp(earlier.bytes, now.bytes, now.length) == 0;
}

__attribute__((minsize)) static bool continues(const JuiEngine *engine, const JuiHistory *line, const JuiChange *last) {
    uint32_t cause = engine->input_cause;
    bool same_kind = line->hint != jui_change_other && last->kind == line->hint;
    bool typed = same_kind && line->hint_caret == line->caret && line->hint_caret != history_none;
    return typed || (cause != 0 && last->cause == cause);
}

__attribute__((minsize)) static void drop_unchanged(JuiHistory *line) {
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

__attribute__((minsize)) static bool coalesce(JuiEngine *engine, JuiHistory *line, const LocalBatch *batch) {
    JuiChange *last = line->done > 0 ? &line->changes[line->done - 1] : 0;
    if (last == 0 || !continues(engine, line, last) || !same_path(engine, line, last) ||
        has_delete(line->bytes + last->start + last->before, last->after) ||
        has_delete(engine->local, batch->writer.used) ||
        last->start + last->before + batch->writer.used > jui_history_bytes) {
        return false;
    }
    memcpy(line->bytes + last->start + last->before, engine->local, batch->writer.used);
    last->after = batch->writer.used;
    last->cause = engine->input_cause;
    line->used = last->start + last->before + last->after;
    drop_unchanged(line);
    return true;
}

static void truncate(JuiHistory *line) {
    line->count = line->done;
    line->used = line->done > 0 ? line->changes[line->done - 1].start + line->changes[line->done - 1].before + line->changes[line->done - 1].after : 0;
}

__attribute__((minsize)) static void record_change(JuiEngine *engine, JuiHistory *line, const LocalBatch *batch) {
    if (line->surface != batch->surface || line->count == 0) {
        jui_frame_history_forget(engine, line->surface);
        line->surface = batch->surface;
    }
    truncate(line);
    if (!store_change(engine, line, batch)) {
        jui_frame_history_forget(engine, line->surface);
        engine->history_dropped = engine->input_cause;
    }
}

__attribute__((minsize)) static bool within(JuiBytes outer, JuiBytes inner) {
    bool prefix = inner.length >= outer.length && memcmp(outer.bytes, inner.bytes, outer.length) == 0;
    return prefix && (inner.length == outer.length || inner.bytes[outer.length] == '/');
}

__attribute__((minsize)) static bool run_touches(const uint8_t *bytes, uint32_t length, JuiBytes path) {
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

__attribute__((minsize)) static bool touches(const JuiEngine *engine, const JuiHistory *line, const LocalBatch *batch) {
    if (line->surface != batch->surface) {
        return false;
    }
    JuiBytes path = path_of(engine->local);
    for (uint32_t i = 0; i < line->count; i++) {
        const JuiChange *change = &line->changes[i];
        if (run_touches(line->bytes + change->start + change->before, change->after, path)) {
            return true;
        }
    }
    return false;
}

__attribute__((minsize)) static void pass_masked(JuiEngine *engine, JuiHistory *line, const LocalBatch *batch) {
    if (touches(engine, line, batch)) {
        jui_frame_history_forget(engine, line->surface);
        memset(line->bytes, 0, sizeof line->bytes);
    } else if (line->surface == batch->surface) {
        truncate(line);
    }
}

__attribute__((minsize)) void history_record(const LocalBatch *batch) {
    JuiEngine *engine = context_engine();
    JuiHistory *line = &engine->history;
    if (batch->writer.failed || batch->writer.used == 0) {
        return;
    }
    if (batch->masked) {
        pass_masked(engine, line, batch);
    } else {
        record_change(engine, line, batch);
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

__attribute__((minsize)) void history_replay(JuiEngine *engine, const uint8_t *bytes, uint32_t length) {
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
        if (status != jui_apply_ok) {
            engine->frame.refused++;
        }
        offset += header->length;
    }
}

__attribute__((minsize)) static void replay_change(JuiEngine *engine, uint32_t start, uint32_t length) {
    jui_frame_enter(engine);
    Edit edit;
    bool editing = edit_open(&edit);
    history_replay(engine, engine->history.bytes + start, length);
    if (editing) {
        edit_follow(&edit);
    }
    engine->focus.compose_start = 0;
    engine->focus.compose_end = 0;
    engine->history.caret = history_none;
}

__attribute__((noinline, minsize)) static bool step_history(JuiEngine *engine, uint32_t surface, bool undo) {
    JuiHistory *line = &engine->history;
    if (line->surface != surface || (undo ? line->done == 0 : line->done == line->count)) {
        return false;
    }
    uint32_t index = undo ? line->done - 1 : line->done;
    line->done = undo ? index : index + 1;
    const JuiChange *change = &line->changes[index];
    uint32_t refused = engine->frame.refused;
    replay_change(engine, undo ? change->start : change->start + change->before, undo ? change->before : change->after);
    if (engine->frame.refused > refused && has_delete(line->bytes + change->start, change->before + change->after)) {
        jui_frame_history_forget(engine, surface);
    }
    return true;
}

__attribute__((minsize)) bool jui_frame_undo(JuiEngine *engine, uint32_t surface) {
    return step_history(engine, surface, true);
}

__attribute__((minsize)) bool jui_frame_redo(JuiEngine *engine, uint32_t surface) {
    return step_history(engine, surface, false);
}

__attribute__((minsize)) void jui_frame_history_forget(JuiEngine *engine, uint32_t surface) {
    JuiHistory *line = &engine->history;
    if (surface == line->surface) {
        line->count = 0;
        line->done = 0;
        line->used = 0;
        line->caret = history_none;
    }
}

__attribute__((minsize)) uint32_t jui_frame_history_state(const JuiEngine *engine, uint32_t surface) {
    const JuiHistory *line = &engine->history;
    if (surface != line->surface) {
        return 0;
    }
    return (line->done > 0 ? jui_history_can_undo : 0) | (line->done < line->count ? jui_history_can_redo : 0);
}

__attribute__((minsize)) static uint32_t surface_of(SdkNode node) {
    if (!context_node(node)) {
        return history_none;
    }
    JuiEngine *engine = context_engine();
    return jui_component_surface(&engine->tables, engine->frame.row[node]);
}

__attribute__((minsize)) void sdk_history_step(SdkNode node) {
    JuiEngine *engine = context_engine();
    JuiHistory *line = context_node(node) ? &engine->history : 0;
    if (line != 0 && line->done > 0) {
        line->changes[line->done - 1].kind = jui_change_other;
        line->changes[line->done - 1].cause = 0;
    }
    engine->history_dropped = 0;
}

void sdk_history_quiet(SdkNode node) {
    if (context_node(node)) {
        context_engine()->history_mode = context_history_quiet;
    }
}

void sdk_history_join(SdkNode node) {
    if (context_node(node)) {
        context_engine()->history_mode = context_history_join;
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

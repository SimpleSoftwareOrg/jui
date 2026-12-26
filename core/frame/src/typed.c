#include "context.h"
#include "edit.h"
#include "history.h"

#include <string.h>

#include "core/frame/editing.h"

static JuiBytes path_of(const RecordsDataWrite *record) {
    return (JuiBytes){records_span_bytes(&record->header, record->path), record->path.length};
}

static uint32_t node_at(const JuiData *data, uint32_t surface, JuiBytes path) {
    return jui_data_find(data, jui_data_root(data, surface), path);
}

static uint32_t name_of(const JuiData *data, const RecordsDataWrite *record) {
    static const uint8_t name[] = {'i', 'd'};
    JuiBytes path = path_of(record);
    JuiBytes row = path;
    while (row.length > 0 && path.bytes[row.length - 1] != '/') {
        row.length--;
    }
    row.length -= row.length > 0 ? 1 : 0;
    uint32_t known = jui_data_find(data, node_at(data, record->surface, row), (JuiBytes){name, sizeof name});
    return (jui_bytes_hash(path) ^ jui_bytes_hash(jui_data_text(data, known)) << 1) + record->surface;
}

static uint32_t key_of(const JuiTypedField *field, double number, JuiBytes text) {
    uint32_t halves[] = {0, 0};
    memcpy(halves, &number, sizeof halves);
    uint32_t words = field->masked ? text.length : jui_bytes_hash(text);
    return words ^ field->name ^ halves[0] ^ halves[1];
}

static uint32_t key_in(const JuiTypedField *field, const RecordsDataWrite *record) {
    return key_of(field, record->number, (JuiBytes){records_span_bytes(&record->header, record->text), record->text.length});
}

static JuiTypedField *field_of(JuiEngine *engine, uint32_t name) {
    JuiTypedField *found = 0;
    for (uint32_t i = 0; i < jui_typed_fields; i++) {
        JuiTypedField *field = &engine->typed.fields[i];
        found = field->name == name && engine->clock < field->time + jui_typed_told_us ? field : found;
    }
    return found;
}

static JuiTypedField *opened(JuiEngine *engine, const RecordsDataWrite *record, uint32_t name) {
    JuiTypedField *field = &engine->typed.fields[engine->typed.opened % jui_typed_fields];
    engine->typed.opened++;
    JuiBytes path = path_of(record);
    memcpy(field->path, path.bytes, path.length);
    field->length = path.length;
    field->name = name;
    field->surface = record->surface;
    field->masked = edit_masked(engine->frame.editor_node);
    uint32_t node = node_at(&engine->data, record->surface, path);
    field->newest = key_of(field, history_number(&engine->data, node), jui_data_text(&engine->data, node));
    field->before = field->newest;
    return field;
}

static bool clears(const RecordsDataWrite *record) {
    return record->text.length == 0 && (record->value == records_value_string || record->value == records_value_null);
}

static bool edits_text(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && (frame->text_editors[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

static bool typed_over(const JuiEngine *engine, const JuiTypedField *field, uint32_t key, bool cleared) {
    const JuiTyped *typed = &engine->typed;
    bool among = typed->told || engine->clock < field->time + jui_typed_us;
    bool found = key == field->before;
    for (uint32_t i = 0; i < jui_typed_over; i++) {
        found = found || (among && typed->over[i] == key);
    }
    return found && !(field->chosen && cleared) && key != field->newest && field->saved < jui_local_bytes;
}

static void note_newest(JuiEngine *engine, JuiTypedField *field, uint32_t key) {
    JuiTyped *typed = &engine->typed;
    typed->over[typed->next % jui_typed_over] = field->newest;
    typed->next++;
    field->newest = key;
    field->time = engine->clock;
    field->chosen = false;
}

static bool opens(const JuiEngine *engine, const RecordsDataWrite *record) {
    bool text = record->value != records_value_boolean && record->path.length <= jui_typed_path;
    return text && jui_frame_editor_at(engine, engine->frame.editor_node);
}

const RecordsDataWrite *jui_frame_typed(JuiEngine *engine, const RecordsDataWrite *record, bool own) {
    uint32_t name = name_of(&engine->data, record);
    JuiTypedField *field = field_of(engine, name);
    if (own && field == 0 && opens(engine, record)) {
        field = opened(engine, record, name);
    }
    if (field == 0) {
        return record;
    }
    uint32_t key = key_in(field, record);
    if (!own) {
        bool late = typed_over(engine, field, key, clears(record));
        field->name = late ? name : 0;
        return late ? (const void *)(engine->local + field->saved) : record;
    }
    note_newest(engine, field, key);
    return record;
}

void jui_frame_typed_note(JuiEngine *engine) {
    if (engine->data_unsettled && !engine->typed.stale) {
        return;
    }
    engine->typed.stale = false;
    RecordsWriter writer;
    records_writer_open(&writer, engine->local, sizeof engine->local, engine->input_cause);
    for (uint32_t i = 0; i < jui_typed_fields; i++) {
        JuiTypedField *field = &engine->typed.fields[i];
        JuiBytes path = {field->path, field->length};
        uint32_t start = writer.used;
        field->saved = history_put(&writer, field->surface, path, node_at(&engine->data, field->surface, path)) ? start : jui_local_bytes;
    }
}

void jui_frame_typed_end(JuiEngine *engine, uint32_t node) {
    bool at_editor = jui_frame_editor_at(engine, node);
    bool chosen = !at_editor && edits_text(&engine->frame, node);
    engine->typed.told = at_editor || chosen;
    if (!engine->typed.told) {
        memset(&engine->typed, 0, sizeof engine->typed);
    }
    for (uint32_t i = 0; chosen && i < jui_typed_fields; i++) {
        engine->typed.fields[i].chosen = true;
    }
}

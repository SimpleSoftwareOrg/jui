#include "context.h"

#include <string.h>

enum {
    action_event = 'e'
};

typedef struct {
    JuiBytes bytes;
    uint32_t offset;
} Reader;

static bool put(JuiEngine *engine, const void *bytes, uint32_t length) {
    if (length > jui_outbox_bytes - engine->outbox_used) {
        return false;
    }
    if (length > 0) {
        memcpy(engine->outbox + engine->outbox_used, bytes, length);
    }
    engine->outbox_used += length;
    return true;
}

static bool put_word(JuiEngine *engine, uint32_t word) {
    return put(engine, &word, context_word);
}

static bool put_span(JuiEngine *engine, JuiBytes span) {
    return put_word(engine, span.length) && put(engine, span.bytes, span.length);
}

static JuiBytes read_span(Reader *reader) {
    JuiBytes span = {0, 0};
    uint32_t length = 0;
    if (reader->bytes.length - reader->offset < context_word) {
        reader->offset = reader->bytes.length;
        return span;
    }
    memcpy(&length, reader->bytes.bytes + reader->offset, context_word);
    reader->offset += context_word;
    if (length > reader->bytes.length - reader->offset) {
        reader->offset = reader->bytes.length;
        return span;
    }
    span.bytes = reader->bytes.bytes + reader->offset;
    span.length = length;
    reader->offset += length;
    return span;
}

static uint32_t read_word(Reader *reader) {
    uint32_t word = 0;
    if (reader->bytes.length - reader->offset >= context_word) {
        memcpy(&word, reader->bytes.bytes + reader->offset, context_word);
        reader->offset += context_word;
    }
    return word;
}

static bool put_value(JuiEngine *engine, JuiValue value) {
    JuiBytes text = {0, 0};
    bool fine = put_word(engine, value.type);
    if (value.type == jui_type_number) {
        return fine && put(engine, &value.number.mantissa, sizeof value.number.mantissa) && put_word(engine, value.number.scale);
    }
    if (value.type == jui_type_bool) {
        return fine && put_word(engine, value.flag ? 1 : 0);
    }
    if (value.type == jui_type_string && jui_expr_text(&engine->expr, value, &text) == jui_expr_ok) {
        return fine && put_span(engine, text);
    }
    return fine;
}

static bool put_context(JuiEngine *engine, uint32_t node, Reader *reader) {
    uint32_t count = read_word(reader);
    bool fine = put_word(engine, count);
    for (uint32_t i = 0; i < count && fine; i++) {
        JuiBytes key = read_span(reader);
        JuiExprInput input = {read_span(reader), &engine->data, engine->frame.context[node]};
        JuiValue value;
        memset(&value, 0, sizeof value);
        if (jui_expr_eval(&engine->expr, input, &value) != jui_expr_ok) {
            memset(&value, 0, sizeof value);
        }
        fine = put_span(engine, key) && put_value(engine, value);
    }
    return fine;
}

static bool put_header(JuiEngine *engine) {
    engine->outbox_sequence++;
    return put_word(engine, 0) && put_word(engine, jui_record_action) && put_word(engine, engine->outbox_sequence) &&
           put_word(engine, engine->input_cause) && put_word(engine, engine->frame.digest) && put_word(engine, engine->clock_low) &&
           put_word(engine, engine->clock_high);
}

static bool put_source(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    uint32_t surface = jui_component_surface(&engine->tables, row);
    return put_span(engine, jui_surface_id(&engine->tables, surface)) && put_span(engine, jui_component_id(&engine->tables, row)) &&
           put_word(engine, engine->frame.item[node]);
}

void sdk_action(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiBytes code = jui_component_slot(&engine->tables, engine->frame.row[node], slot);
    if (code.length == 0 || code.bytes[0] != action_event) {
        return;
    }
    Reader reader = {code, 1};
    uint32_t start = engine->outbox_used;
    bool fine = put_header(engine) && put_source(engine, node) && put_span(engine, read_span(&reader)) && put_context(engine, node, &reader);
    if (!fine) {
        engine->outbox_used = start;
        engine->frame.refused++;
        return;
    }
    uint32_t length = engine->outbox_used - start;
    memcpy(engine->outbox + start, &length, context_word);
}

JuiBytes jui_engine_outbox(const JuiEngine *engine) {
    JuiBytes bytes = {engine->outbox, engine->outbox_used};
    return bytes;
}

void jui_engine_outbox_clear(JuiEngine *engine) {
    engine->outbox_used = 0;
}

JuiBytes jui_engine_draw_text(const JuiEngine *engine, const JuiDraw *draw) {
    JuiBytes text = {engine->frame.text + draw->text_offset, draw->text_length};
    return text;
}

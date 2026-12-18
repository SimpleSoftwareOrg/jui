#include "parts.h"

#include <string.h>

enum {
    apply_word = sizeof(uint32_t),
    kind_offset = 4,
    sequence_offset = 8
};

typedef struct {
    JuiBytes bytes;
    uint32_t offset;
    bool bad;
} Body;

static uint32_t word_at(JuiBytes bytes, uint32_t offset) {
    uint32_t word = 0;
    memcpy(&word, bytes.bytes + offset, apply_word);
    return word;
}

static uint32_t take_word(Body *body) {
    if (body->bytes.length - body->offset < apply_word) {
        body->bad = true;
        return 0;
    }
    uint32_t word = word_at(body->bytes, body->offset);
    body->offset += apply_word;
    return word;
}

static JuiBytes take_span(Body *body) {
    JuiBytes span = {0, 0};
    uint32_t length = take_word(body);
    if (body->bad || length > body->bytes.length - body->offset) {
        body->bad = true;
        return span;
    }
    span.bytes = body->bytes.bytes + body->offset;
    span.length = length;
    body->offset += length;
    return span;
}

static JuiApplyStatus from_tables(JuiTablesStatus status) {
    switch (status) {
    case jui_tables_ok: return jui_apply_ok;
    case jui_tables_full: return jui_apply_full;
    case jui_tables_exists:
    case jui_tables_missing: return jui_apply_integrity;
    case jui_tables_unknown_catalog: return jui_apply_catalog;
    default: return jui_apply_malformed;
    }
}

static JuiApplyStatus create_surface(JuiEngine *engine, Body *body) {
    JuiBytes identifier = take_span(body);
    JuiBytes catalog = take_span(body);
    uint32_t surface = jui_row_none;
    if (body->bad) {
        return jui_apply_malformed;
    }
    JuiApplyStatus status = from_tables(jui_surface_create(&engine->tables, identifier, catalog, &surface));
    if (status != jui_apply_ok) {
        return status;
    }
    if (jui_data_open(&engine->data, surface) != jui_data_ok) {
        jui_surface_delete(&engine->tables, surface);
        return jui_apply_full;
    }
    engine->surface = surface;
    return jui_apply_ok;
}

static JuiApplyStatus update_component(JuiEngine *engine, Body *body) {
    JuiComponent component;
    memset(&component, 0, sizeof component);
    component.surface = jui_surface_find(&engine->tables, take_span(body));
    component.identifier = take_span(body);
    component.catalog = take_word(body);
    component.kind = take_word(body);
    for (uint32_t slot = 0; slot < sdk_slot_count; slot++) {
        component.slots[slot] = take_span(body);
    }
    component.children = take_span(body);
    if (body->bad) {
        return jui_apply_malformed;
    }
    if (component.surface == jui_row_none) {
        return jui_apply_integrity;
    }
    return from_tables(jui_component_put(&engine->tables, &component));
}

static JuiApplyStatus update_data(JuiEngine *engine, Body *body) {
    uint32_t surface = jui_surface_find(&engine->tables, take_span(body));
    JuiBytes path = take_span(body);
    JuiBytes value = take_span(body);
    if (body->bad) {
        return jui_apply_malformed;
    }
    if (surface == jui_row_none) {
        return jui_apply_integrity;
    }
    JuiDataStatus status = jui_data_set(&engine->data, surface, path, value);
    if (status == jui_data_invalid || status == jui_data_full) {
        return status == jui_data_full ? jui_apply_full : jui_apply_data;
    }
    if (status == jui_data_ok) {
        jui_tables_mark(&engine->tables, surface, path);
    }
    return jui_apply_ok;
}

static uint32_t any_surface(const JuiTables *tables) {
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        if (jui_surface_id(tables, surface).length > 0) {
            return surface;
        }
    }
    return jui_row_none;
}

static JuiApplyStatus delete_surface(JuiEngine *engine, Body *body) {
    uint32_t surface = jui_surface_find(&engine->tables, take_span(body));
    if (body->bad) {
        return jui_apply_malformed;
    }
    if (surface == jui_row_none) {
        return jui_apply_integrity;
    }
    jui_surface_delete(&engine->tables, surface);
    jui_data_close(&engine->data, surface);
    engine->surface = engine->surface == surface ? any_surface(&engine->tables) : engine->surface;
    return jui_apply_ok;
}

static JuiApplyStatus pointer(JuiEngine *engine, Body *body) {
    uint32_t phase = take_word(body);
    uint32_t left = take_word(body);
    uint32_t top = take_word(body);
    uint32_t amount = take_word(body);
    if (body->bad) {
        return jui_apply_malformed;
    }
    input_pointer(engine, phase, sdk_point(left, top), amount);
    return jui_apply_ok;
}

static JuiApplyStatus single_input(JuiEngine *engine, Body *body, uint32_t kind) {
    uint32_t first = take_word(body);
    uint32_t second = kind == jui_record_resize || kind == jui_record_tick ? take_word(body) : 0;
    if (body->bad) {
        return jui_apply_malformed;
    }
    if (kind == jui_record_key) {
        input_key(engine, first);
    } else if (kind == jui_record_text) {
        input_text(engine, first);
    } else if (kind == jui_record_resize) {
        engine->viewport = sdk_size(first, second);
    } else {
        engine->clock_low = first;
        engine->clock_high = second;
    }
    return jui_apply_ok;
}

static JuiApplyStatus dispatch_record(JuiEngine *engine, Body *body, uint32_t kind) {
    switch (kind) {
    case jui_record_create_surface: return create_surface(engine, body);
    case jui_record_update_component: return update_component(engine, body);
    case jui_record_update_data: return update_data(engine, body);
    case jui_record_delete_surface: return delete_surface(engine, body);
    case jui_record_pointer: return pointer(engine, body);
    case jui_record_key:
    case jui_record_text:
    case jui_record_resize:
    case jui_record_tick: return single_input(engine, body, kind);
    default: return jui_apply_unknown_kind;
    }
}

JuiApplyStatus jui_engine_apply(JuiEngine *engine, JuiBytes record) {
    if (record.length < jui_record_header_bytes || word_at(record, 0) != record.length) {
        return jui_apply_malformed;
    }
    uint32_t kind = word_at(record, kind_offset);
    Body body = {record, jui_record_header_bytes, false};
    if (kind >= jui_record_pointer) {
        engine->input_cause = word_at(record, sequence_offset);
    }
    JuiApplyStatus status = dispatch_record(engine, &body, kind);
    return status == jui_apply_ok && body.offset != record.length ? jui_apply_malformed : status;
}

void jui_engine_init(JuiEngine *engine) {
    jui_tables_init(&engine->tables);
    jui_data_init(&engine->data);
    memset(&engine->frame, 0, sizeof engine->frame);
    engine->focus.row = jui_row_none;
    engine->focus.item = jui_row_none;
    engine->focus.caret = 0;
    engine->focus.anchor = 0;
    engine->focus.pressed_row = jui_row_none;
    engine->outbox_used = 0;
    engine->outbox_sequence = 0;
    engine->surface = jui_row_none;
    engine->viewport = 0;
    engine->clock_low = 0;
    engine->clock_high = 0;
    engine->input_cause = 0;
}

void jui_engine_frame(JuiEngine *engine) {
    jui_frame_enter(engine);
    build_frame(engine);
    passes_run(engine);
    engine->frame.digest = jui_frame_digest(&engine->frame);
    jui_tables_clean(&engine->tables);
}

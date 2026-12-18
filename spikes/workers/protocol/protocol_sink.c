#include "protocol_sink.h"

#include "json_tokenizer.h"
#include "protocol_ids.h"
#include "records.h"

enum {
    envelope_depth = 1,
    body_depth = 2,
    component_depth = 4,
    children_depth = 5,
    surface_columns = 16,
    surface_text_capacity = 64
};

enum message_kind {
    message_none,
    message_create_surface,
    message_update_components,
    message_other
};

enum pending_key {
    pending_none,
    pending_id,
    pending_type,
    pending_children,
    pending_surface
};

typedef struct {
    uint8_t *outbox;
    uint32_t capacity;
    uint32_t used;
    uint32_t depth;
    uint32_t message;
    uint32_t pending;
    uint32_t in_children;
    uint32_t component;
    uint32_t type;
    uint32_t child_count;
    uint32_t sequence;
    uint32_t message_count;
    uint32_t failures;
} ProtocolSink;

static ProtocolSink sink;
static struct json_tokenizer tokenizer;
static char surface_text[surface_text_capacity];
static uint32_t surface_text_length;

static uint32_t text_is(const char *text, uint32_t length, const char *name) {
    uint32_t index = 0;
    while (index < length && name[index] != 0 && name[index] == text[index]) {
        index++;
    }
    return index == length && name[index] == 0;
}

static void append(const void *record) {
    sink.used = record_append(sink.outbox, sink.used, sink.capacity, record);
}

static void emit_component(void) {
    if (sink.component >= record_component_cap) {
        sink.failures++;
        return;
    }
    ComponentRecord record = {record_header(record_kind_component, ++sink.sequence, sink.message_count), 0,
                              sink.component, sink.type, sink.child_count};
    append(&record);
}

static void emit_document_end(void) {
    if (sink.message == message_create_surface) {
        SurfaceRecord record = {record_header(record_kind_surface, ++sink.sequence, sink.message_count), 0,
                                surface_columns};
        append(&record);
    } else if (sink.message == message_update_components) {
        CommitRecord record = {record_header(record_kind_commit, ++sink.sequence, sink.message_count), 0,
                               protocol_id_count()};
        append(&record);
    }
    sink.message = message_none;
    sink.depth = 0;
    sink.message_count++;
}

static void begin_component(void) {
    sink.component = record_component_cap;
    sink.type = 0;
    sink.child_count = 0;
}

static void open_container(enum json_event event) {
    sink.depth++;
    if (event == JSON_OBJECT_BEGIN && sink.depth == component_depth && sink.message == message_update_components) {
        begin_component();
    }
    sink.in_children = event == JSON_ARRAY_BEGIN && sink.depth == children_depth && sink.pending == pending_children;
    sink.pending = pending_none;
}

static void close_container(enum json_event event) {
    if (event == JSON_OBJECT_END && sink.depth == component_depth && sink.message == message_update_components) {
        emit_component();
    }
    if (sink.depth == children_depth) {
        sink.in_children = 0;
    }
    sink.depth--;
}

static uint32_t message_from_key(const char *text, uint32_t length) {
    if (text_is(text, length, "createSurface")) {
        return message_create_surface;
    }
    if (text_is(text, length, "updateComponents")) {
        return message_update_components;
    }
    return text_is(text, length, "version") ? sink.message : message_other;
}

static uint32_t pending_from_key(const char *text, uint32_t length) {
    if (sink.depth == body_depth) {
        return text_is(text, length, "surfaceId") ? pending_surface : pending_none;
    }
    if (sink.depth != component_depth) {
        return pending_none;
    }
    if (text_is(text, length, "id")) {
        return pending_id;
    }
    if (text_is(text, length, "component")) {
        return pending_type;
    }
    return text_is(text, length, "children") ? pending_children : pending_none;
}

static void accept_key(const char *text, uint32_t length) {
    if (sink.depth == envelope_depth) {
        sink.message = message_from_key(text, length);
    }
    sink.pending = pending_from_key(text, length);
}

static void keep_surface_text(const char *text, uint32_t length) {
    surface_text_length = length < surface_text_capacity ? length : surface_text_capacity;
    __builtin_memcpy(surface_text, text, surface_text_length);
}

static void accept_string(const char *text, uint32_t length) {
    if (sink.in_children && sink.depth == children_depth) {
        sink.child_count++;
    } else if (sink.pending == pending_id) {
        sink.component = protocol_id_intern(text, length);
    } else if (sink.pending == pending_type) {
        sink.type = protocol_type_lookup(text, length);
    } else if (sink.pending == pending_surface && sink.message == message_create_surface) {
        keep_surface_text(text, length);
    }
    sink.pending = pending_none;
}

static enum jui_code on_event(void *context, enum json_event event, const char *text, uint32_t length) {
    (void)context;
    switch (event) {
    case JSON_OBJECT_BEGIN:
    case JSON_ARRAY_BEGIN:
        open_container(event);
        break;
    case JSON_OBJECT_END:
    case JSON_ARRAY_END:
        close_container(event);
        break;
    case JSON_KEY:
        accept_key(text, length);
        break;
    case JSON_STRING:
        accept_string(text, length);
        break;
    case JSON_DOCUMENT_END:
        emit_document_end();
        break;
    default:
        sink.pending = pending_none;
        break;
    }
    return JUI_OK;
}

static void on_failure(void *context, enum jui_code code) {
    (void)context;
    (void)code;
    sink.failures++;
}

void protocol_sink_start(void) {
    struct json_sink callbacks = {on_event, on_failure, 0};
    json_tokenizer_init(&tokenizer, callbacks);
}

uint32_t protocol_sink_feed(const char *json, uint32_t length, uint8_t *outbox, uint32_t capacity) {
    sink.outbox = outbox;
    sink.capacity = capacity;
    sink.used = 0;
    json_tokenizer_feed(&tokenizer, json, length);
    return sink.used;
}

const char *protocol_surface_text(uint32_t *length) {
    *length = surface_text_length;
    return surface_text;
}

uint32_t protocol_sink_failures(void) {
    return sink.failures;
}

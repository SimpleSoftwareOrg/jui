#include <string.h>

#include "builder_internal.h"
#include "jui_data.h"
#include "jui_tables.h"

struct named_slot {
    const char *name;
    uint8_t slot;
    uint16_t field;
    uint8_t kinds;
};

#define KIND_BIT(kind) ((uint8_t)(1u << (kind)))
#define SURFACE_KINDS                                                                                   \
    (KIND_BIT(JUI_MESSAGE_CREATE_SURFACE) | KIND_BIT(JUI_MESSAGE_UPDATE_COMPONENTS) |                   \
     KIND_BIT(JUI_MESSAGE_UPDATE_DATA_MODEL) | KIND_BIT(JUI_MESSAGE_DELETE_SURFACE))

static const struct named_slot payload_slots[] = {
    {"surfaceId", SLOT_SURFACE_ID, FIELD_SURFACE_ID, SURFACE_KINDS},
    {"catalogId", SLOT_CATALOG_ID, FIELD_CATALOG_ID, KIND_BIT(JUI_MESSAGE_CREATE_SURFACE)},
    {"sendDataModel", SLOT_SEND_DATA_MODEL, FIELD_SEND_DATA_MODEL, KIND_BIT(JUI_MESSAGE_CREATE_SURFACE)},
    {"components", SLOT_COMPONENTS, FIELD_COMPONENTS,
     KIND_BIT(JUI_MESSAGE_CREATE_SURFACE) | KIND_BIT(JUI_MESSAGE_UPDATE_COMPONENTS)},
    {"dataModel", SLOT_DATA_MODEL, FIELD_DATA_MODEL, KIND_BIT(JUI_MESSAGE_CREATE_SURFACE)},
    {"metadata", SLOT_METADATA, FIELD_METADATA, KIND_BIT(JUI_MESSAGE_CREATE_SURFACE)},
    {"path", SLOT_PATH, FIELD_PATH, KIND_BIT(JUI_MESSAGE_UPDATE_DATA_MODEL)},
    {"value", SLOT_VALUE, FIELD_VALUE, KIND_BIT(JUI_MESSAGE_UPDATE_DATA_MODEL)},
};

static const char *const kind_names[] = {
    "",
    "createSurface",
    "updateComponents",
    "updateDataModel",
    "deleteSurface",
    "callRendererFunction",
    "agentFunctionResponse",
};

static const char *const component_reserved_keys[] = {"@accessibility", "@metadata", "@checks"};
static const char *const value_reserved_keys[] = {"@path", "@call"};

static struct builder_frame *top_frame(struct jui_protocol *protocol)
{
    return &protocol->builder.frames[protocol->builder.depth];
}

static int text_is(const char *text, uint32_t length, const char *expected)
{
    return strlen(expected) == length && memcmp(text, expected, length) == 0;
}

static int is_container(enum json_event event)
{
    return event == JSON_OBJECT_BEGIN || event == JSON_ARRAY_BEGIN;
}

static int is_identifier_start(uint8_t byte)
{
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_' || byte >= 0x80;
}

int builder_is_identifier(const char *text, uint32_t length)
{
    uint32_t index;
    if (length == 0 || !is_identifier_start((uint8_t)text[0])) {
        return 0;
    }
    for (index = 1; index < length; index++) {
        uint8_t byte = (uint8_t)text[index];
        if (!is_identifier_start(byte) && !(byte >= '0' && byte <= '9')) {
            return 0;
        }
    }
    return 1;
}

static int is_reserved_key(const char *text, uint32_t length)
{
    return length >= 1 && text[0] == '@' && (length == 1 || text[1] != '@');
}

static int in_list(const char *text, uint32_t length, const char *const *list, size_t count)
{
    size_t index;
    for (index = 0; index < count; index++) {
        if (text_is(text, length, list[index])) {
            return 1;
        }
    }
    return 0;
}

static void push_frame(struct jui_protocol *protocol, uint8_t context, int is_array, uint16_t node)
{
    struct jui_builder *builder = &protocol->builder;
    struct builder_frame *frame;
    builder->depth++;
    frame = &builder->frames[builder->depth];
    memset(frame, 0, sizeof *frame);
    frame->context = context;
    frame->is_array = (uint8_t)is_array;
    frame->node = node;
    frame->segment_start = builder->key_path_length;
    frame->segment_end = builder->key_path_length;
}

static void pop_frame(struct jui_protocol *protocol)
{
    struct jui_builder *builder = &protocol->builder;
    builder->key_path_length = builder->frames[builder->depth].segment_start;
    builder->depth--;
}

static void append_path_byte(struct jui_builder *builder, char byte)
{
    if (builder->key_path_length < JUI_KEY_PATH_CAP) {
        builder->key_path[builder->key_path_length++] = byte;
    }
}

static void set_key_segment(struct jui_builder *builder, struct builder_frame *frame, const char *text, uint32_t length)
{
    uint32_t index;
    builder->key_path_length = frame->segment_start;
    append_path_byte(builder, '/');
    for (index = 0; index < length; index++) {
        if (text[index] == '~' || text[index] == '/') {
            append_path_byte(builder, '~');
            append_path_byte(builder, text[index] == '~' ? '0' : '1');
        } else {
            append_path_byte(builder, text[index]);
        }
    }
    frame->segment_end = builder->key_path_length;
}

static uint32_t append_bounded(char *out, uint32_t length, const char *text, uint32_t text_length)
{
    while (text_length > 0 && length < JUI_KEY_PATH_CAP) {
        out[length++] = *text++;
        text_length--;
    }
    return length;
}

static uint32_t append_index(char *out, uint32_t length, uint32_t value)
{
    char digits[12];
    uint32_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    length = append_bounded(out, length, "/", 1);
    while (count > 0) {
        length = append_bounded(out, length, &digits[--count], 1);
    }
    return length;
}

static void format_path(const struct jui_builder *builder, char *out)
{
    uint32_t length = 0;
    uint16_t level = builder->depth >= 2 ? 2 : 1;
    for (; level <= builder->depth; level++) {
        const struct builder_frame *frame = &builder->frames[level];
        if (frame->is_array && frame->elements > 0) {
            length = append_index(out, length, (uint32_t)(frame->elements - 1));
        } else if (!frame->is_array) {
            length = append_bounded(out, length, builder->key_path + frame->segment_start,
                                    (uint32_t)(frame->segment_end - frame->segment_start));
        }
    }
    out[length] = 0;
}

static void copy_surface_id(struct jui_protocol *protocol)
{
    struct jui_builder *builder = &protocol->builder;
    uint32_t length = 0;
    const char *text = "";
    if (builder->surface_atom != 0) {
        text = atom_text(&protocol->store, builder->surface_atom, &length);
    }
    memcpy(builder->result.surface_id, text, length);
    builder->result.surface_id[length] = 0;
}

enum jui_code builder_fail_at(struct jui_protocol *protocol, enum jui_code code, const char *message, const char *path)
{
    struct jui_builder *builder = &protocol->builder;
    size_t length = strlen(path);
    if (length > JUI_KEY_PATH_CAP) {
        length = JUI_KEY_PATH_CAP;
    }
    builder->result.code = code;
    builder->result.kind = builder->kind;
    builder->result.message = message;
    memcpy(builder->result.path, path, length);
    builder->result.path[length] = 0;
    copy_surface_id(protocol);
    builder->failure_prepared = 1;
    return code;
}

enum jui_code builder_fail(struct jui_protocol *protocol, enum jui_code code, const char *message)
{
    char path[JUI_KEY_PATH_CAP + 1];
    format_path(&protocol->builder, path);
    return builder_fail_at(protocol, code, message, path);
}

void builder_reset(struct jui_builder *builder)
{
    builder->depth = 0;
    builder->key_path_length = 0;
    builder->data_path_length = 0;
    builder->kind = JUI_MESSAGE_NONE;
    builder->has_version = 0;
    builder->version_ok = 0;
    builder->has_path = 0;
    builder->has_value = 0;
    builder->send_data_model = 0;
    builder->capture_role = ROLE_NONE;
    builder->failure_prepared = 0;
    builder->seen_fields = 0;
    builder->capture_depth = 0;
    builder->surface_atom = 0;
    builder->catalog_atom = 0;
    builder->pending_key_atom = 0;
    builder->staged_head = 0;
    builder->staged_tail = 0;
    builder->data_root = 0;
}

static enum jui_code skip_value(struct jui_protocol *protocol, enum json_event event)
{
    if (is_container(event)) {
        push_frame(protocol, CONTEXT_SKIP, event == JSON_ARRAY_BEGIN, 0);
    }
    return JUI_OK;
}

static enum jui_code unknown_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *message)
{
    if (protocol->store.strict) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, message);
    }
    frame->slot = SLOT_SKIP;
    return JUI_OK;
}

static enum jui_code claim_field(struct jui_protocol *protocol, uint16_t field)
{
    if (protocol->builder.seen_fields & field) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Duplicate message field");
    }
    protocol->builder.seen_fields |= field;
    return JUI_OK;
}

static enum jui_code envelope_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                  uint32_t length)
{
    uint8_t kind;
    if (text_is(text, length, "version")) {
        frame->slot = SLOT_VERSION;
        return claim_field(protocol, FIELD_VERSION);
    }
    for (kind = JUI_MESSAGE_CREATE_SURFACE; kind <= JUI_MESSAGE_AGENT_FUNCTION_RESPONSE; kind++) {
        if (text_is(text, length, kind_names[kind])) {
            if (protocol->builder.kind != JUI_MESSAGE_NONE) {
                return builder_fail(protocol, JUI_VALIDATION_FAILED, "Message contains multiple conflicting update actions");
            }
            protocol->builder.kind = kind;
            frame->slot = SLOT_KIND;
            return JUI_OK;
        }
    }
    return unknown_key(protocol, frame, "Unknown message key");
}

static enum jui_code payload_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                 uint32_t length)
{
    size_t index;
    uint8_t kind = protocol->builder.kind;
    if (kind == JUI_MESSAGE_CALL_RENDERER_FUNCTION || kind == JUI_MESSAGE_AGENT_FUNCTION_RESPONSE) {
        frame->slot = SLOT_SKIP;
        return JUI_OK;
    }
    for (index = 0; index < sizeof payload_slots / sizeof payload_slots[0]; index++) {
        const struct named_slot *named = &payload_slots[index];
        if ((named->kinds & KIND_BIT(kind)) && text_is(text, length, named->name)) {
            frame->slot = named->slot;
            return claim_field(protocol, named->field);
        }
    }
    return unknown_key(protocol, frame, "Unknown message field");
}

static enum jui_code component_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                   uint32_t length)
{
    struct jui_store *store = &protocol->store;
    uint16_t row = frame->node;
    uint16_t atom;
    if (text_is(text, length, "id")) {
        frame->slot = SLOT_COMPONENT_ID;
        return JUI_OK;
    }
    if (text_is(text, length, "component")) {
        frame->slot = SLOT_COMPONENT_TYPE;
        return JUI_OK;
    }
    if (text_is(text, length, "@catalogId")) {
        frame->slot = SLOT_COMPONENT_CATALOG;
        return JUI_OK;
    }
    if (is_reserved_key(text, length) && !in_list(text, length, component_reserved_keys, 3)) {
        return builder_fail(protocol, JUI_INVALID_RESERVED_KEY, "Unrecognized reserved key in component");
    }
    atom = atom_intern(store, text, length);
    if (atom == 0) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Property key exceeds the atom caps");
    }
    if (component_find_property(store, row, atom) != 0) {
        atom_release(store, atom);
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Duplicate component property");
    }
    protocol->builder.pending_key_atom = atom;
    frame->slot = SLOT_PROPERTY;
    return JUI_OK;
}

static enum jui_code capture_write(struct jui_protocol *protocol, const char *bytes, uint32_t length)
{
    if (!arena_append(&protocol->store, bytes, length)) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component property arena cap reached");
    }
    return JUI_OK;
}

static enum jui_code capture_write_escape(struct jui_protocol *protocol, uint8_t byte)
{
    static const char hex[] = "0123456789abcdef";
    char escaped[6] = {'\\', 'u', '0', '0', hex[byte >> 4], hex[byte & 15]};
    if (byte == '"' || byte == '\\') {
        escaped[1] = (char)byte;
        return capture_write(protocol, escaped, 2);
    }
    return capture_write(protocol, escaped, 6);
}

static enum jui_code capture_write_string(struct jui_protocol *protocol, const char *text, uint32_t length)
{
    uint32_t start = 0;
    uint32_t index;
    enum jui_code code = capture_write(protocol, "\"", 1);
    for (index = 0; index < length && code == JUI_OK; index++) {
        uint8_t byte = (uint8_t)text[index];
        if (byte < 0x20 || byte == '"' || byte == '\\') {
            code = capture_write(protocol, text + start, index - start);
            if (code == JUI_OK) {
                code = capture_write_escape(protocol, byte);
            }
            start = index + 1;
        }
    }
    if (code == JUI_OK) {
        code = capture_write(protocol, text + start, length - start);
    }
    if (code == JUI_OK) {
        code = capture_write(protocol, "\"", 1);
    }
    return code;
}

static enum jui_code capture_write_value(struct jui_protocol *protocol, enum json_event event, const char *text,
                                         uint32_t length)
{
    switch (event) {
    case JSON_OBJECT_BEGIN:
        push_frame(protocol, CONTEXT_CAPTURE, 0, 0);
        return capture_write(protocol, "{", 1);
    case JSON_ARRAY_BEGIN:
        push_frame(protocol, CONTEXT_CAPTURE, 1, 0);
        return capture_write(protocol, "[", 1);
    case JSON_STRING:
        return capture_write_string(protocol, text, length);
    case JSON_NUMBER:
        return capture_write(protocol, text, length);
    case JSON_TRUE:
        return capture_write(protocol, "true", 4);
    case JSON_FALSE:
        return capture_write(protocol, "false", 5);
    default:
        return capture_write(protocol, "null", 4);
    }
}

static enum jui_code add_edge(struct jui_protocol *protocol, uint16_t row, const char *text, uint32_t length,
                              uint8_t role)
{
    struct jui_store *store = &protocol->store;
    uint16_t atom = atom_intern(store, text, length);
    if (atom == 0) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Child reference exceeds the atom caps");
    }
    if (edge_append(store, row, atom, role) == 0) {
        atom_release(store, atom);
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component edge cap reached");
    }
    return JUI_OK;
}

static uint16_t capture_row(struct jui_protocol *protocol)
{
    return protocol->builder.frames[protocol->builder.capture_depth].node;
}

static enum jui_code begin_capture(struct jui_protocol *protocol, uint16_t row, enum json_event event,
                                   const char *text, uint32_t length)
{
    struct jui_store *store = &protocol->store;
    struct jui_builder *builder = &protocol->builder;
    uint16_t key = builder->pending_key_atom;
    uint16_t property;
    uint32_t block;
    builder->pending_key_atom = 0;
    property = property_append(store, row, key);
    if (property == 0) {
        atom_release(store, key);
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component property cap reached");
    }
    block = arena_open(store, JUI_OWNER_PROPERTY, property);
    if (block == JUI_NO_BLOCK) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component property arena cap reached");
    }
    store->properties.block[property] = block;
    builder->capture_depth = builder->depth;
    builder->capture_role = atom_equals(store, key, "child") ? ROLE_CHILD : atom_equals(store, key, "children") ? ROLE_CHILDREN : ROLE_NONE;
    if (builder->capture_role == ROLE_CHILD && event == JSON_STRING) {
        enum jui_code code = add_edge(protocol, row, text, length, JUI_EDGE_CHILD);
        if (code != JUI_OK) {
            return code;
        }
    }
    {
        enum jui_code code = capture_write_value(protocol, event, text, length);
        if (code == JUI_OK && !is_container(event)) {
            arena_close(store);
        }
        return code;
    }
}

static enum jui_code capture_edges(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event,
                                   const char *text, uint32_t length)
{
    struct jui_builder *builder = &protocol->builder;
    if (builder->depth != builder->capture_depth + 1 || builder->capture_role != ROLE_CHILDREN || event != JSON_STRING) {
        return JUI_OK;
    }
    if (frame->is_array) {
        return add_edge(protocol, capture_row(protocol), text, length, JUI_EDGE_CHILDREN);
    }
    if (frame->slot == SLOT_TEMPLATE_ID) {
        return add_edge(protocol, capture_row(protocol), text, length, JUI_EDGE_TEMPLATE);
    }
    return JUI_OK;
}

static enum jui_code capture_value(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event,
                                   const char *text, uint32_t length)
{
    enum jui_code code = capture_edges(protocol, frame, event, text, length);
    if (code != JUI_OK) {
        return code;
    }
    if (frame->is_array) {
        if (frame->has_items) {
            code = capture_write(protocol, ",", 1);
            if (code != JUI_OK) {
                return code;
            }
        }
        frame->has_items = 1;
    }
    return capture_write_value(protocol, event, text, length);
}

static enum jui_code capture_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                 uint32_t length)
{
    struct jui_builder *builder = &protocol->builder;
    enum jui_code code = JUI_OK;
    if (is_reserved_key(text, length) && !in_list(text, length, value_reserved_keys, 2)) {
        return builder_fail(protocol, JUI_INVALID_RESERVED_KEY, "Unrecognized reserved key in value");
    }
    if (frame->has_items) {
        code = capture_write(protocol, ",", 1);
    }
    frame->has_items = 1;
    if (code == JUI_OK) {
        code = capture_write_string(protocol, text, length);
    }
    if (code == JUI_OK) {
        code = capture_write(protocol, ":", 1);
    }
    frame->slot = SLOT_NONE;
    if (builder->depth == builder->capture_depth + 1 && builder->capture_role == ROLE_CHILDREN &&
        text_is(text, length, "componentId")) {
        frame->slot = SLOT_TEMPLATE_ID;
    }
    return code;
}

static uint8_t data_kind_for(enum json_event event)
{
    switch (event) {
    case JSON_OBJECT_BEGIN:
        return JUI_DATA_OBJECT;
    case JSON_ARRAY_BEGIN:
        return JUI_DATA_ARRAY;
    case JSON_STRING:
        return JUI_DATA_STRING;
    case JSON_NUMBER:
        return JUI_DATA_NUMBER;
    case JSON_TRUE:
        return JUI_DATA_TRUE;
    case JSON_FALSE:
        return JUI_DATA_FALSE;
    default:
        return JUI_DATA_NULL;
    }
}

static enum jui_code fill_data_node(struct jui_protocol *protocol, uint16_t node, enum json_event event,
                                    const char *text, uint32_t length)
{
    struct jui_store *store = &protocol->store;
    uint8_t kind = data_kind_for(event);
    store->nodes.kind[node] = kind;
    if (kind == JUI_DATA_STRING || kind == JUI_DATA_NUMBER) {
        uint32_t block = arena_allocate(store, text, length, JUI_OWNER_DATA_VALUE, node);
        if (block == JUI_NO_BLOCK) {
            return builder_fail(protocol, JUI_DATA_ERROR, "Data model arena cap reached");
        }
        store->nodes.value_block[node] = block;
    }
    if (is_container(event)) {
        push_frame(protocol, CONTEXT_DATA, event == JSON_ARRAY_BEGIN, node);
    }
    return JUI_OK;
}

static enum jui_code begin_data_root(struct jui_protocol *protocol, enum json_event event, const char *text,
                                     uint32_t length)
{
    uint16_t node = node_allocate(&protocol->store, JUI_DATA_NULL);
    if (node == 0) {
        return builder_fail(protocol, JUI_DATA_ERROR, "Data model node cap reached");
    }
    protocol->builder.data_root = node;
    protocol->builder.has_value = 1;
    return fill_data_node(protocol, node, event, text, length);
}

static enum jui_code data_value(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event,
                                const char *text, uint32_t length)
{
    uint16_t node = frame->pending;
    frame->pending = 0;
    if (frame->is_array) {
        node = node_allocate(&protocol->store, JUI_DATA_NULL);
        if (node == 0) {
            return builder_fail(protocol, JUI_DATA_ERROR, "Data model node cap reached");
        }
        node_append_child(&protocol->store, frame->node, node);
    }
    return fill_data_node(protocol, node, event, text, length);
}

static enum jui_code data_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                              uint32_t length)
{
    struct jui_store *store = &protocol->store;
    uint16_t existing = node_find_member(store, frame->node, text, length);
    uint16_t node;
    if (existing != 0) {
        node_free_tree(store, existing);
    }
    node = node_allocate(store, JUI_DATA_NULL);
    if (node == 0) {
        return builder_fail(protocol, JUI_DATA_ERROR, "Data model node cap reached");
    }
    node_append_child(store, frame->node, node);
    store->nodes.key_block[node] = arena_allocate(store, text, length, JUI_OWNER_DATA_KEY, node);
    if (store->nodes.key_block[node] == JUI_NO_BLOCK) {
        return builder_fail(protocol, JUI_DATA_ERROR, "Data model arena cap reached");
    }
    frame->pending = node;
    return JUI_OK;
}

static enum jui_code expect_string(struct jui_protocol *protocol, enum json_event event, const char *message)
{
    if (event != JSON_STRING) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, message);
    }
    return JUI_OK;
}

static enum jui_code intern_into(struct jui_protocol *protocol, uint16_t *target, const char *text, uint32_t length)
{
    uint16_t atom = atom_intern(&protocol->store, text, length);
    if (atom == 0) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Identifier exceeds the atom caps");
    }
    *target = atom;
    return JUI_OK;
}

static enum jui_code envelope_value(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event,
                                    const char *text, uint32_t length)
{
    if (frame->slot == SLOT_VERSION) {
        enum jui_code code = expect_string(protocol, event, "version must be a string");
        protocol->builder.has_version = 1;
        protocol->builder.version_ok = (uint8_t)text_is(text, length, "1.0");
        return code;
    }
    if (frame->slot == SLOT_KIND) {
        if (event != JSON_OBJECT_BEGIN) {
            return builder_fail(protocol, JUI_VALIDATION_FAILED, "Message payload must be an object");
        }
        push_frame(protocol, CONTEXT_PAYLOAD, 0, 0);
        return JUI_OK;
    }
    return skip_value(protocol, event);
}

static enum jui_code container_slot(struct jui_protocol *protocol, enum json_event event, enum json_event expected,
                                    uint8_t context, const char *message)
{
    if (event != expected) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, message);
    }
    push_frame(protocol, context, expected == JSON_ARRAY_BEGIN, 0);
    return JUI_OK;
}

static int is_json_pointer(const char *text, uint32_t length)
{
    uint32_t index;
    if (length > 0 && text[0] != '/') {
        return 0;
    }
    for (index = 0; index < length; index++) {
        if (text[index] == '~' && (index + 1 == length || (text[index + 1] != '0' && text[index + 1] != '1'))) {
            return 0;
        }
    }
    return 1;
}

static enum jui_code path_value(struct jui_protocol *protocol, enum json_event event, const char *text, uint32_t length)
{
    enum jui_code code = expect_string(protocol, event, "path must be a string");
    if (code != JUI_OK) {
        return code;
    }
    if (!is_json_pointer(text, length)) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "path must be a JSON Pointer");
    }
    if (length > JUI_DATA_PATH_CAP) {
        return builder_fail(protocol, JUI_DATA_ERROR, "Path exceeds the path cap");
    }
    memcpy(protocol->builder.data_path, text, length);
    protocol->builder.data_path_length = (uint16_t)length;
    protocol->builder.has_path = 1;
    return JUI_OK;
}

static enum jui_code payload_string(struct jui_protocol *protocol, uint16_t *target, enum json_event event,
                                    const char *text, uint32_t length, const char *message)
{
    enum jui_code code = expect_string(protocol, event, message);
    if (code != JUI_OK) {
        return code;
    }
    return intern_into(protocol, target, text, length);
}

static enum jui_code payload_value(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event,
                                   const char *text, uint32_t length)
{
    struct jui_builder *builder = &protocol->builder;
    switch (frame->slot) {
    case SLOT_SURFACE_ID:
        return payload_string(protocol, &builder->surface_atom, event, text, length, "surfaceId must be a string");
    case SLOT_CATALOG_ID:
        return payload_string(protocol, &builder->catalog_atom, event, text, length, "catalogId must be a string");
    case SLOT_SEND_DATA_MODEL:
        if (event != JSON_TRUE && event != JSON_FALSE) {
            return builder_fail(protocol, JUI_VALIDATION_FAILED, "sendDataModel must be a boolean");
        }
        builder->send_data_model = event == JSON_TRUE;
        return JUI_OK;
    case SLOT_COMPONENTS:
        return container_slot(protocol, event, JSON_ARRAY_BEGIN, CONTEXT_COMPONENT_LIST, "components must be an array");
    case SLOT_METADATA:
        return container_slot(protocol, event, JSON_OBJECT_BEGIN, CONTEXT_METADATA, "metadata must be an object");
    case SLOT_DATA_MODEL:
        if (event != JSON_OBJECT_BEGIN) {
            return builder_fail(protocol, JUI_VALIDATION_FAILED, "dataModel must be an object");
        }
        return begin_data_root(protocol, event, text, length);
    case SLOT_VALUE:
        return begin_data_root(protocol, event, text, length);
    case SLOT_PATH:
        return path_value(protocol, event, text, length);
    default:
        return skip_value(protocol, event);
    }
}

static enum jui_code component_list_value(struct jui_protocol *protocol, enum json_event event)
{
    struct jui_builder *builder = &protocol->builder;
    uint16_t row;
    if (event != JSON_OBJECT_BEGIN) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component must be an object");
    }
    row = component_allocate(&protocol->store);
    if (row == 0) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component cap reached");
    }
    if (builder->staged_tail == 0) {
        builder->staged_head = row;
    } else {
        protocol->store.components.next[builder->staged_tail] = row;
    }
    builder->staged_tail = row;
    push_frame(protocol, CONTEXT_COMPONENT, 0, row);
    return JUI_OK;
}

static enum jui_code component_identity(struct jui_protocol *protocol, uint16_t *target, enum json_event event,
                                        const char *text, uint32_t length, int must_be_identifier)
{
    if (*target != 0) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Duplicate component field");
    }
    if (event != JSON_STRING) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component field must be a string");
    }
    if (must_be_identifier && !builder_is_identifier(text, length)) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Component id must be a UAX #31 identifier");
    }
    return intern_into(protocol, target, text, length);
}

static enum jui_code component_value(struct jui_protocol *protocol, struct builder_frame *frame,
                                     enum json_event event, const char *text, uint32_t length)
{
    struct jui_components *components = &protocol->store.components;
    uint16_t row = frame->node;
    switch (frame->slot) {
    case SLOT_COMPONENT_ID:
        return component_identity(protocol, &components->id[row], event, text, length, 1);
    case SLOT_COMPONENT_TYPE:
        return component_identity(protocol, &components->type[row], event, text, length, 0);
    case SLOT_COMPONENT_CATALOG:
        return component_identity(protocol, &components->catalog[row], event, text, length, 0);
    default:
        return begin_capture(protocol, row, event, text, length);
    }
}

static enum jui_code metadata_value(struct jui_protocol *protocol, struct builder_frame *frame, enum json_event event)
{
    if (frame->slot == SLOT_EXTENSIONS) {
        return container_slot(protocol, event, JSON_OBJECT_BEGIN, CONTEXT_EXTENSIONS, "extensions must be an object");
    }
    return skip_value(protocol, event);
}

static enum jui_code begin_message(struct jui_protocol *protocol, enum json_event event)
{
    builder_reset(&protocol->builder);
    protocol->store.transaction++;
    if (event != JSON_OBJECT_BEGIN) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "A message must be a JSON object");
    }
    push_frame(protocol, CONTEXT_ENVELOPE, 0, 0);
    return JUI_OK;
}

static enum jui_code accept_value(struct jui_protocol *protocol, enum json_event event, const char *text,
                                  uint32_t length)
{
    struct builder_frame *frame;
    if (protocol->builder.depth == 0) {
        return begin_message(protocol, event);
    }
    frame = top_frame(protocol);
    if (frame->is_array) {
        frame->elements++;
    }
    switch (frame->context) {
    case CONTEXT_ENVELOPE:
        return envelope_value(protocol, frame, event, text, length);
    case CONTEXT_PAYLOAD:
        return payload_value(protocol, frame, event, text, length);
    case CONTEXT_COMPONENT_LIST:
        return component_list_value(protocol, event);
    case CONTEXT_COMPONENT:
        return component_value(protocol, frame, event, text, length);
    case CONTEXT_CAPTURE:
        return capture_value(protocol, frame, event, text, length);
    case CONTEXT_DATA:
        return data_value(protocol, frame, event, text, length);
    case CONTEXT_METADATA:
        return metadata_value(protocol, frame, event);
    default:
        return skip_value(protocol, event);
    }
}

static enum jui_code metadata_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                  uint32_t length)
{
    if (text_is(text, length, "extensions")) {
        frame->slot = SLOT_EXTENSIONS;
        return JUI_OK;
    }
    return unknown_key(protocol, frame, "metadata only holds extensions");
}

static enum jui_code extensions_key(struct jui_protocol *protocol, struct builder_frame *frame, const char *text,
                                    uint32_t length)
{
    frame->slot = SLOT_SKIP;
    if (!builder_is_identifier(text, length)) {
        return builder_fail(protocol, JUI_VALIDATION_FAILED, "Extension key must be a UAX #31 identifier");
    }
    return JUI_OK;
}

static enum jui_code accept_key(struct jui_protocol *protocol, const char *text, uint32_t length)
{
    struct builder_frame *frame = top_frame(protocol);
    set_key_segment(&protocol->builder, frame, text, length);
    switch (frame->context) {
    case CONTEXT_ENVELOPE:
        return envelope_key(protocol, frame, text, length);
    case CONTEXT_PAYLOAD:
        return payload_key(protocol, frame, text, length);
    case CONTEXT_COMPONENT:
        return component_key(protocol, frame, text, length);
    case CONTEXT_CAPTURE:
        return capture_key(protocol, frame, text, length);
    case CONTEXT_DATA:
        return data_key(protocol, frame, text, length);
    case CONTEXT_METADATA:
        return metadata_key(protocol, frame, text, length);
    case CONTEXT_EXTENSIONS:
        return extensions_key(protocol, frame, text, length);
    default:
        frame->slot = SLOT_SKIP;
        return JUI_OK;
    }
}

static enum jui_code close_frame(struct jui_protocol *protocol)
{
    struct jui_builder *builder = &protocol->builder;
    struct builder_frame *frame = top_frame(protocol);
    enum jui_code code = JUI_OK;
    if (frame->context == CONTEXT_CAPTURE) {
        code = capture_write(protocol, frame->is_array ? "]" : "}", 1);
        pop_frame(protocol);
        if (code == JUI_OK && builder->depth == builder->capture_depth) {
            arena_close(&protocol->store);
            builder->capture_role = ROLE_NONE;
        }
        return code;
    }
    pop_frame(protocol);
    return JUI_OK;
}

static enum jui_code on_event(void *context, enum json_event event, const char *text, uint32_t length)
{
    struct jui_protocol *protocol = context;
    switch (event) {
    case JSON_DOCUMENT_END:
        {
            enum jui_code code = builder_commit(protocol);
            if (code == JUI_OK) {
                builder_report_success(protocol);
            }
            return code;
        }
    case JSON_KEY:
        return accept_key(protocol, text, length);
    case JSON_OBJECT_END:
    case JSON_ARRAY_END:
        return close_frame(protocol);
    default:
        return accept_value(protocol, event, text, length);
    }
}

static const char *default_message(enum jui_code code)
{
    if (code == JUI_RECURSION_LIMIT_EXCEEDED) {
        return "JSON nesting exceeds the depth cap";
    }
    return "Malformed JSON or a string over the string cap";
}

static void on_failure(void *context, enum jui_code code)
{
    struct jui_protocol *protocol = context;
    struct jui_builder *builder = &protocol->builder;
    if (!builder->failure_prepared) {
        builder_fail(protocol, code, default_message(code));
    }
    builder_rollback(protocol);
    if (protocol->on_result != NULL) {
        protocol->on_result(protocol->context, &builder->result);
    }
    builder_reset(builder);
}

void jui_protocol_init(struct jui_protocol *protocol, const struct jui_config *config)
{
    struct json_sink sink;
    uint8_t index;
    store_init(&protocol->store);
    memset(&protocol->builder, 0, sizeof protocol->builder);
    protocol->store.strict = config->strict;
    protocol->store.catalog_count = config->catalog_count > JUI_CATALOG_CAP ? JUI_CATALOG_CAP : config->catalog_count;
    for (index = 0; index < protocol->store.catalog_count; index++) {
        protocol->store.catalogs[index] = config->catalogs[index];
    }
    protocol->on_result = config->on_result;
    protocol->context = config->context;
    sink.on_event = on_event;
    sink.on_failure = on_failure;
    sink.context = protocol;
    json_tokenizer_init(&protocol->tokenizer, sink);
}

enum jui_code jui_protocol_feed(struct jui_protocol *protocol, const char *bytes, size_t length)
{
    return json_tokenizer_feed(&protocol->tokenizer, bytes, length);
}

enum jui_code jui_protocol_end_frame(struct jui_protocol *protocol)
{
    return json_tokenizer_finish(&protocol->tokenizer);
}

uint8_t jui_surface_lookup(const struct jui_protocol *protocol, const char *surface_id, uint32_t length)
{
    uint16_t atom = atom_find(&protocol->store, surface_id, length);
    if (atom == 0) {
        return 0;
    }
    return surface_find(&protocol->store, atom);
}

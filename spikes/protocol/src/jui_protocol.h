#ifndef JUI_PROTOCOL_H
#define JUI_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#include "json_tokenizer.h"
#include "jui_store.h"

enum jui_message_kind {
    JUI_MESSAGE_NONE = 0,
    JUI_MESSAGE_CREATE_SURFACE,
    JUI_MESSAGE_UPDATE_COMPONENTS,
    JUI_MESSAGE_UPDATE_DATA_MODEL,
    JUI_MESSAGE_DELETE_SURFACE,
    JUI_MESSAGE_CALL_RENDERER_FUNCTION,
    JUI_MESSAGE_AGENT_FUNCTION_RESPONSE
};

struct jui_result {
    enum jui_code code;
    uint8_t kind;
    const char *message;
    char surface_id[JUI_ATOM_LENGTH_CAP + 1];
    char path[JUI_KEY_PATH_CAP + 1];
};

typedef void jui_result_handler(void *context, const struct jui_result *result);

struct jui_config {
    uint8_t strict;
    uint8_t catalog_count;
    const struct jui_catalog *const *catalogs;
    jui_result_handler *on_result;
    void *context;
};

struct builder_frame {
    uint8_t context;
    uint8_t slot;
    uint8_t is_array;
    uint8_t has_items;
    uint16_t elements;
    uint16_t node;
    uint16_t pending;
    uint16_t segment_start;
    uint16_t segment_end;
};

struct jui_builder {
    struct builder_frame frames[JUI_JSON_DEPTH_CAP + 1];
    char key_path[JUI_KEY_PATH_CAP];
    char data_path[JUI_DATA_PATH_CAP];
    uint16_t depth;
    uint16_t key_path_length;
    uint16_t data_path_length;
    uint8_t kind;
    uint8_t has_version;
    uint8_t version_ok;
    uint8_t has_path;
    uint8_t has_value;
    uint8_t send_data_model;
    uint8_t capture_role;
    uint8_t failure_prepared;
    uint16_t seen_fields;
    uint16_t capture_depth;
    uint16_t surface_atom;
    uint16_t catalog_atom;
    uint16_t pending_key_atom;
    uint16_t staged_head;
    uint16_t staged_tail;
    uint16_t data_root;
    struct jui_result result;
};

struct jui_protocol {
    struct json_tokenizer tokenizer;
    struct jui_builder builder;
    struct jui_store store;
    jui_result_handler *on_result;
    void *context;
};

void jui_protocol_init(struct jui_protocol *protocol, const struct jui_config *config);
enum jui_code jui_protocol_feed(struct jui_protocol *protocol, const char *bytes, size_t length);
enum jui_code jui_protocol_end_frame(struct jui_protocol *protocol);

uint8_t jui_surface_lookup(const struct jui_protocol *protocol, const char *surface_id, uint32_t length);

#endif

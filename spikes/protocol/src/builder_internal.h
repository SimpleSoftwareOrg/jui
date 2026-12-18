#ifndef BUILDER_INTERNAL_H
#define BUILDER_INTERNAL_H

#include "jui_protocol.h"

enum builder_context {
    CONTEXT_ENVELOPE = 1,
    CONTEXT_PAYLOAD,
    CONTEXT_COMPONENT_LIST,
    CONTEXT_COMPONENT,
    CONTEXT_CAPTURE,
    CONTEXT_DATA,
    CONTEXT_METADATA,
    CONTEXT_EXTENSIONS,
    CONTEXT_SKIP
};

enum builder_slot {
    SLOT_NONE = 0,
    SLOT_VERSION,
    SLOT_KIND,
    SLOT_SURFACE_ID,
    SLOT_CATALOG_ID,
    SLOT_SEND_DATA_MODEL,
    SLOT_COMPONENTS,
    SLOT_DATA_MODEL,
    SLOT_METADATA,
    SLOT_EXTENSIONS,
    SLOT_PATH,
    SLOT_VALUE,
    SLOT_COMPONENT_ID,
    SLOT_COMPONENT_TYPE,
    SLOT_COMPONENT_CATALOG,
    SLOT_PROPERTY,
    SLOT_TEMPLATE_ID,
    SLOT_SKIP
};

enum builder_field {
    FIELD_VERSION = 1u << 0,
    FIELD_SURFACE_ID = 1u << 1,
    FIELD_CATALOG_ID = 1u << 2,
    FIELD_SEND_DATA_MODEL = 1u << 3,
    FIELD_COMPONENTS = 1u << 4,
    FIELD_DATA_MODEL = 1u << 5,
    FIELD_METADATA = 1u << 6,
    FIELD_PATH = 1u << 7,
    FIELD_VALUE = 1u << 8
};

enum capture_role {
    ROLE_NONE = 0,
    ROLE_CHILD,
    ROLE_CHILDREN
};

enum jui_code builder_fail(struct jui_protocol *protocol, enum jui_code code, const char *message);
enum jui_code builder_fail_at(struct jui_protocol *protocol, enum jui_code code, const char *message, const char *path);
void builder_reset(struct jui_builder *builder);
int builder_is_identifier(const char *text, uint32_t length);
enum jui_code builder_commit(struct jui_protocol *protocol);
void builder_rollback(struct jui_protocol *protocol);
void builder_report_success(struct jui_protocol *protocol);
void builder_destroy_surface(struct jui_store *store, uint8_t surface);

#endif

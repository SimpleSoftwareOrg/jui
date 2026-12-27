#ifndef JUI_PROTOCOL_CATALOGS_CATALOGS_H
#define JUI_PROTOCOL_CATALOGS_CATALOGS_H

#include <stdint.h>

enum {
    catalog_kind_any = 0,
    catalog_kind_string = 1,
    catalog_kind_number = 2,
    catalog_kind_boolean = 3,
    catalog_kind_dynamic_string = 4,
    catalog_kind_dynamic_number = 5,
    catalog_kind_dynamic_boolean = 6,
    catalog_kind_dynamic_string_list = 7,
    catalog_kind_dynamic_value = 8,
    catalog_kind_component_id = 9,
    catalog_kind_component_list = 10,
    catalog_kind_child_list = 11,
    catalog_kind_action = 12,
    catalog_kind_enum = 13,
    catalog_kind_dynamic_enum = 14,
    catalog_kind_object = 15,
    catalog_kind_array = 16,
    catalog_kind_void = 17,
    catalog_kind_validation = 18,
    catalog_kind_binding = 19,
    catalog_kind_count = 20
};

enum { catalog_property_required = 1, catalog_property_closed = 2, catalog_property_members = 4, catalog_property_basic_names = 8 };

enum { catalog_name_basic_bit = 0x8000, catalog_name_shared_head = 2 };

enum { catalog_bound_minimum = 1, catalog_bound_maximum = 2, catalog_bound_exclusive_minimum = 4, catalog_bound_exclusive_maximum = 8 };

enum { catalog_slot_none = 255 };

enum { catalog_type_declared = 1, catalog_type_closed = 2, catalog_type_checkable = 4 };

enum { catalog_function_renderer = 1, catalog_function_agent = 2, catalog_function_closed = 4, catalog_function_activation = 8 };

enum { catalog_open_components = 1, catalog_open_functions = 2, catalog_package_layout = 4 };

typedef struct {
    uint16_t name;
    uint8_t kind;
    uint8_t flags;
    uint16_t first;
    uint8_t count;
    uint8_t slot;
} CatalogProperty;

typedef struct {
    uint16_t name;
    uint16_t flags;
    uint16_t first;
    uint16_t count;
    uint16_t parents;
    uint16_t parent_count;
    uint16_t children;
    uint16_t child_count;
    uint16_t locations;
    uint16_t location_count;
} CatalogType;

typedef struct {
    uint16_t name;
    uint8_t returns;
    uint8_t flags;
    uint16_t first;
    uint16_t count;
} CatalogFunction;

typedef struct {
    uint16_t pattern;
    uint8_t kind;
    uint8_t key;
} CatalogLocation;

typedef struct {
    uint16_t row;
    uint16_t flags;
    double minimum;
    double maximum;
} CatalogBound;

typedef struct {
    const char *catalog_id;
    const char *version;
    const char *strings;
    const uint16_t *names;
    const CatalogType *types;
    const CatalogProperty *properties;
    const CatalogFunction *functions;
    uint32_t type_count;
    uint32_t function_count;
    uint32_t flags;
    const CatalogLocation *locations;
    uint64_t hash;
    const char *definition;
    const uint16_t *size_hints;
    const uint16_t *defaults;
    const uint16_t *type_metadata;
    const CatalogBound *bounds;
    uint32_t bound_count;
} ProtocolCatalog;

extern const ProtocolCatalog protocol_catalog_basic;
extern const char protocol_catalog_basic_extensions[];
extern const ProtocolCatalog protocol_catalog_nav;
extern const ProtocolCatalog protocol_catalog_overlay;
extern const ProtocolCatalog protocol_catalog_table;
extern const ProtocolCatalog protocol_catalog_form;
extern const ProtocolCatalog protocol_catalog_display;
extern const ProtocolCatalog protocol_catalog_pos;
extern const ProtocolCatalog protocol_catalog_chart;
extern const ProtocolCatalog protocol_catalog_edit;
extern const ProtocolCatalog protocol_catalog_log;
extern const ProtocolCatalog protocol_catalog_dock;
extern const ProtocolCatalog protocol_catalog_work;
extern const ProtocolCatalog protocol_catalog_code;
extern const ProtocolCatalog protocol_catalog_track;
extern const ProtocolCatalog protocol_catalog_mark;
extern const ProtocolCatalog *const protocol_catalog_defaults[];
extern const uint32_t protocol_catalog_default_count;

#endif

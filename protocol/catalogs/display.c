#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_display_names[] = {32786, 59, 54, 86, 92, 143, 151, 159, 167, 206, 208, 210, 212};
static const CatalogType protocol_catalog_display_types[] = {{39, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {77, 1, 5, 6, 0, 0, 0, 0, 1, 1},
    {123, 1, 11, 5, 0, 0, 0, 0, 2, 1}, {187, 1, 16, 5, 0, 0, 0, 0, 3, 1}, {225, 1, 21, 5, 0, 0, 0, 0, 4, 0}, {258, 1, 26, 5, 0, 0, 0, 0, 4, 0}};
static const CatalogProperty protocol_catalog_display_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {10, catalog_kind_boolean, 0, 0, 0, 1}, {16, catalog_kind_action, 0, 0, 0, 2}, {23, catalog_kind_child_list, 1, 0, 0, 255},
    {32, catalog_kind_number, 0, 0, 0, 7}, {44, catalog_kind_dynamic_string, 1, 0, 0, 0}, {50, catalog_kind_string, 1, 0, 0, 1},
    {63, catalog_kind_enum, 0, 0, 60, 2}, {68, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {23, catalog_kind_child_list, 0, 0, 0, 255},
    {32, catalog_kind_number, 0, 0, 0, 7}, {102, catalog_kind_enum, 0, 3, 2, 0}, {107, catalog_kind_boolean, 0, 0, 0, 1},
    {115, catalog_kind_boolean, 0, 0, 0, 2}, {23, catalog_kind_child_list, 1, 0, 0, 255}, {32, catalog_kind_number, 0, 0, 0, 7},
    {132, catalog_kind_dynamic_string, 0, 0, 0, 0}, {137, catalog_kind_dynamic_string, 1, 0, 0, 1}, {173, catalog_kind_enum, 0, 5, 4, 2},
    {181, catalog_kind_component_id, 0, 0, 0, 255}, {32, catalog_kind_number, 0, 0, 0, 7}, {200, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {214, catalog_kind_enum, 0, 9, 4, 1}, {220, catalog_kind_number, 0, 0, 0, 2}, {44, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {32, catalog_kind_number, 0, 0, 0, 7}, {232, catalog_kind_dynamic_string, 1, 0, 0, 0}, {236, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {248, catalog_kind_dynamic_number, 0, 0, 0, 2}, {254, catalog_kind_enum, 8, 7, 5, 3}, {32, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_display_locations[] = {{23, catalog_kind_child_list, 3}, {23, catalog_kind_child_list, 4},
    {23, catalog_kind_child_list, 3}, {181, catalog_kind_component_id, 3}};
static const uint16_t protocol_catalog_display_size_hints[] = {0, 0, 0, 0, 0, 0, 0, 0, 160, 160, 0, 0};
static const uint16_t protocol_catalog_display_type_metadata[] = {0, 0, 0, 0, 267, 0};
static const CatalogBound protocol_catalog_display_bounds[] = {{23, 1, 21.0, 0.0}};
static const char protocol_catalog_display_strings[] =
    "selection" "\000"
    "lines" "\000"
    "action" "\000"
    "children" "\000"
    "weight" "\000"
    "Tree" "\000"
    "label" "\000"
    "key" "\000"
    "localBar" "\000"
    "icon" "\000"
    "expanded" "\000"
    "TreeItem" "\000"
    "start" "\000"
    "alternate" "\000"
    "mode" "\000"
    "pending" "\000"
    "reverse" "\000"
    "Timeline" "\000"
    "time" "\000"
    "title" "\000"
    "default" "\000"
    "success" "\000"
    "warning" "\000"
    "error" "\000"
    "variant" "\000"
    "child" "\000"
    "TimelineItem" "\000"
    "value" "\000"
    "L" "\000"
    "M" "\000"
    "Q" "\000"
    "H" "\000"
    "level" "\000"
    "size" "\000"
    "QRCode" "\000"
    "url" "\000"
    "description" "\000"
    "ratio" "\000"
    "fit" "\000"
    "Picture" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":160,\"height\":160}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_display = {"io.github.simplesoftwareorg.jui.display.v1", "1.0", protocol_catalog_display_strings,
    protocol_catalog_display_names, protocol_catalog_display_types, protocol_catalog_display_properties, NULL, 6, 0, 4,
    protocol_catalog_display_locations, 0x7b90fc27e6963226u, NULL, protocol_catalog_display_size_hints, NULL, protocol_catalog_display_type_metadata,
    protocol_catalog_display_bounds, 1};

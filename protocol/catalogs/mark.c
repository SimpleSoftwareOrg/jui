#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const CatalogType protocol_catalog_mark_types[] = {{53, 1, 0, 9, 0, 0, 0, 0, 0, 1}, {85, 1, 9, 5, 0, 0, 0, 0, 1, 1}};
static const CatalogProperty protocol_catalog_mark_properties[] = {{0, catalog_kind_component_id, 1, 0, 0, 255},
    {6, catalog_kind_dynamic_number, 0, 0, 0, 0}, {12, catalog_kind_dynamic_boolean, 0, 0, 0, 1}, {15, catalog_kind_any, 0, 0, 0, 2},
    {21, catalog_kind_dynamic_string, 0, 0, 0, 3}, {27, catalog_kind_dynamic_string, 1, 0, 0, 4}, {33, catalog_kind_dynamic_string_list, 0, 0, 0, 5},
    {39, catalog_kind_action, 0, 0, 0, 6}, {46, catalog_kind_number, 0, 0, 0, 7}, {63, catalog_kind_child_list, 1, 0, 0, 255},
    {72, catalog_kind_dynamic_string_list, 1, 0, 0, 0}, {79, catalog_kind_dynamic_number, 0, 0, 0, 1}, {27, catalog_kind_dynamic_string, 1, 0, 0, 2},
    {46, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_mark_locations[] = {{0, catalog_kind_component_id, 0}, {63, catalog_kind_child_list, 0}};
static const char protocol_catalog_mark_strings[] =
    "child" "\000"
    "width" "\000"
    "on" "\000"
    "marks" "\000"
    "place" "\000"
    "label" "\000"
    "words" "\000"
    "action" "\000"
    "weight" "\000"
    "MarkLayer" "\000"
    "children" "\000"
    "labels" "\000"
    "shown" "\000"
    "Compare" "\000"
    "";
const ProtocolCatalog protocol_catalog_mark = {"io.github.simplesoftwareorg.jui.mark.v1", "1.0", protocol_catalog_mark_strings, NULL,
    protocol_catalog_mark_types, protocol_catalog_mark_properties, NULL, 2, 0, 6, protocol_catalog_mark_locations, 0x34b263fe5d20979au, NULL, NULL,
    NULL, NULL, NULL, 0};

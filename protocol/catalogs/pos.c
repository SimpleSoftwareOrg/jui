#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_pos_names[] = {32786, 59, 93};
static const CatalogType protocol_catalog_pos_types[] = {{51, 1, 0, 8, 0, 0, 0, 0, 0, 0}, {75, 1, 8, 3, 0, 0, 0, 0, 0, 1},
    {122, 1, 11, 7, 0, 0, 0, 0, 1, 0}, {152, 1, 18, 7, 0, 0, 0, 0, 1, 0}};
static const CatalogProperty protocol_catalog_pos_properties[] = {{0, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {6, catalog_kind_dynamic_string_list, 1, 0, 0, 1}, {11, catalog_kind_number, 0, 0, 0, 2}, {15, catalog_kind_action, 0, 0, 0, 3},
    {22, catalog_kind_dynamic_string, 0, 0, 0, 4}, {28, catalog_kind_string, 0, 0, 0, 5}, {37, catalog_kind_string, 0, 0, 0, 6},
    {44, catalog_kind_number, 0, 0, 0, 7}, {58, catalog_kind_number, 0, 0, 0, 0}, {66, catalog_kind_child_list, 1, 0, 0, 255},
    {44, catalog_kind_number, 0, 0, 0, 7}, {22, catalog_kind_dynamic_string, 1, 0, 0, 0}, {87, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {102, catalog_kind_enum, 0, 0, 60, 2}, {107, catalog_kind_dynamic_string, 0, 0, 0, 3}, {113, catalog_kind_dynamic_boolean, 0, 0, 0, 4},
    {15, catalog_kind_action, 1, 0, 0, 5}, {44, catalog_kind_number, 0, 0, 0, 7}, {22, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {134, catalog_kind_dynamic_number, 1, 0, 0, 1}, {87, catalog_kind_dynamic_string, 0, 0, 0, 2}, {143, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {148, catalog_kind_number, 0, 0, 0, 4}, {15, catalog_kind_action, 0, 0, 0, 5}, {44, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_number, 1, 0, 0, 0}, {28, catalog_kind_dynamic_string, 1, 0, 0, 1}, {161, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {170, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_pos_functions[] = {{179, catalog_kind_string, 5, 25, 4}};
static const CatalogLocation protocol_catalog_pos_locations[] = {{66, catalog_kind_child_list, 1}};
static const uint16_t protocol_catalog_pos_size_hints[] = {0, 312, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_pos_type_metadata[] = {197, 0, 0, 0};
static const CatalogBound protocol_catalog_pos_bounds[] = {{2, 1, 0.0, 0.0}, {8, 1, 1.0, 0.0}, {22, 1, 0.0, 0.0}};
static const char protocol_catalog_pos_strings[] =
    "value" "\000"
    "keys" "\000"
    "max" "\000"
    "action" "\000"
    "label" "\000"
    "currency" "\000"
    "locale" "\000"
    "weight" "\000"
    "Keypad" "\000"
    "columns" "\000"
    "children" "\000"
    "ProductGrid" "\000"
    "price" "\000"
    "localBar" "\000"
    "icon" "\000"
    "badge" "\000"
    "disabled" "\000"
    "ProductTile" "\000"
    "quantity" "\000"
    "note" "\000"
    "min" "\000"
    "CartLine" "\000"
    "decimals" "\000"
    "grouping" "\000"
    "formatMinorUnits" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":312}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_pos = {"io.github.simplesoftwareorg.jui.pos.v1", "1.0", protocol_catalog_pos_strings,
    protocol_catalog_pos_names, protocol_catalog_pos_types, protocol_catalog_pos_properties, protocol_catalog_pos_functions, 4, 1, 4,
    protocol_catalog_pos_locations, 0x0015e9af6f87da71u, NULL, protocol_catalog_pos_size_hints, NULL, protocol_catalog_pos_type_metadata,
    protocol_catalog_pos_bounds, 3};

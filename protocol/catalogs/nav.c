#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_nav_names[] = {67, 72, 80, 126, 136, 168, 174, 221, 80, 229};
static const CatalogType protocol_catalog_nav_types[] = {{35, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {96, 1, 5, 8, 0, 0, 0, 0, 1, 0},
    {104, 1, 13, 3, 0, 0, 0, 0, 1, 1}, {111, 1, 16, 3, 0, 0, 0, 0, 2, 1}, {161, 1, 19, 6, 0, 0, 0, 0, 3, 1}, {192, 1, 25, 3, 0, 0, 0, 0, 4, 1},
    {243, 1, 28, 5, 0, 0, 0, 0, 5, 1}, {266, 1, 33, 4, 0, 0, 0, 0, 6, 1}};
static const CatalogProperty protocol_catalog_nav_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_array, 1, 0, 0, 1},
    {13, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {43, catalog_kind_dynamic_string, 1, 0, 0, 0}, {49, catalog_kind_enum, 8, 18, 59, 1}, {0, catalog_kind_string, 1, 0, 0, 2},
    {54, catalog_kind_dynamic_string, 0, 0, 0, 3}, {60, catalog_kind_action, 0, 0, 0, 4}, {86, catalog_kind_dynamic_enum, 0, 0, 3, 5},
    {91, catalog_kind_boolean, 0, 0, 0, 6}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {142, catalog_kind_enum, 0, 3, 2, 1}, {150, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {155, catalog_kind_boolean, 0, 0, 0, 3},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {182, catalog_kind_enum, 0, 5, 2, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {203, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {211, catalog_kind_enum, 8, 103, 2, 1}, {236, catalog_kind_enum, 0, 7, 3, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255},
    {28, catalog_kind_number, 0, 0, 0, 7}, {249, catalog_kind_dynamic_string, 1, 0, 0, 0}, {256, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {283, catalog_kind_boolean, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_nav_functions[] = {{291, catalog_kind_void, 5, 37, 2}, {300, catalog_kind_void, 5, 39, 0}};
static const CatalogLocation protocol_catalog_nav_locations[] = {{19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1},
    {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 4}, {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3},
    {19, catalog_kind_child_list, 2}};
static const uint16_t protocol_catalog_nav_size_hints[] = {0, 0, 0, 0, 0, 48, 80, 0, 256, 0, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_nav_defaults[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 278};
static const uint16_t protocol_catalog_nav_type_metadata[] = {0, 0, 306, 351, 395, 0, 0, 0};
static const char protocol_catalog_nav_strings[] =
    "route" "\000"
    "routes" "\000"
    "stack" "\000"
    "children" "\000"
    "weight" "\000"
    "NavHost" "\000"
    "label" "\000"
    "icon" "\000"
    "badge" "\000"
    "action" "\000"
    "none" "\000"
    "warning" "\000"
    "error" "\000"
    "mark" "\000"
    "foot" "\000"
    "NavItem" "\000"
    "NavBar" "\000"
    "NavigationRail" "\000"
    "permanent" "\000"
    "modal" "\000"
    "variant" "\000"
    "open" "\000"
    "dense" "\000"
    "Drawer" "\000"
    "slash" "\000"
    "chevron" "\000"
    "separator" "\000"
    "Breadcrumb" "\000"
    "current" "\000"
    "direction" "\000"
    "process" "\000"
    "finish" "\000"
    "status" "\000"
    "Steps" "\000"
    "chosen" "\000"
    "listWidth" "\000"
    "ListDetail" "\000"
    "false" "\000"
    "replace" "\000"
    "navigate" "\000"
    "back" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"height\":48}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":80}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":256}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_nav = {"io.github.simplesoftwareorg.jui.nav.v1", "1.0", protocol_catalog_nav_strings,
    protocol_catalog_nav_names, protocol_catalog_nav_types, protocol_catalog_nav_properties, protocol_catalog_nav_functions, 8, 2, 4,
    protocol_catalog_nav_locations, 0xd05aa081ff5eb926u, NULL, protocol_catalog_nav_size_hints, protocol_catalog_nav_defaults,
    protocol_catalog_nav_type_metadata, NULL, 0};

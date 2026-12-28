#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_nav_names[] = {32788, 59, 49, 76, 81, 89, 135, 145, 182, 188, 235, 89, 243};
static const CatalogType protocol_catalog_nav_types[] = {{35, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {105, 1, 5, 8, 0, 0, 0, 0, 1, 0},
    {113, 1, 13, 3, 0, 0, 0, 0, 1, 1}, {120, 1, 16, 3, 0, 0, 0, 0, 2, 1}, {175, 1, 19, 7, 0, 0, 0, 0, 3, 1}, {206, 1, 26, 3, 0, 0, 0, 0, 4, 1},
    {257, 1, 29, 5, 0, 0, 0, 0, 5, 1}, {280, 1, 34, 4, 0, 0, 0, 0, 6, 1}};
static const CatalogProperty protocol_catalog_nav_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_array, 1, 0, 0, 1},
    {13, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {43, catalog_kind_dynamic_string, 1, 0, 0, 0}, {58, catalog_kind_enum, 0, 0, 60, 1}, {0, catalog_kind_string, 1, 0, 0, 2},
    {63, catalog_kind_dynamic_string, 0, 0, 0, 3}, {69, catalog_kind_action, 0, 0, 0, 4}, {95, catalog_kind_dynamic_enum, 0, 3, 3, 5},
    {100, catalog_kind_boolean, 0, 0, 0, 6}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {151, catalog_kind_enum, 0, 6, 2, 1}, {159, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {164, catalog_kind_boolean, 0, 0, 0, 3},
    {170, catalog_kind_dynamic_string, 0, 0, 0, 4}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {196, catalog_kind_enum, 0, 8, 2, 0}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {217, catalog_kind_dynamic_number, 1, 0, 0, 0}, {225, catalog_kind_enum, 8, 106, 2, 1}, {250, catalog_kind_enum, 0, 10, 3, 2},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {263, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {270, catalog_kind_dynamic_number, 0, 0, 0, 1}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {297, catalog_kind_boolean, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_nav_functions[] = {{305, catalog_kind_void, 5, 38, 2}, {314, catalog_kind_void, 5, 40, 0}};
static const CatalogLocation protocol_catalog_nav_locations[] = {{19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1},
    {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 5}, {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3},
    {19, catalog_kind_child_list, 2}};
static const uint16_t protocol_catalog_nav_size_hints[] = {0, 0, 0, 0, 0, 48, 80, 0, 256, 0, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_nav_defaults[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 292};
static const uint16_t protocol_catalog_nav_type_metadata[] = {0, 0, 320, 365, 409, 0, 0, 0};
static const char protocol_catalog_nav_strings[] =
    "route" "\000"
    "routes" "\000"
    "stack" "\000"
    "children" "\000"
    "weight" "\000"
    "NavHost" "\000"
    "label" "\000"
    "localBar" "\000"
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
    "note" "\000"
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
    protocol_catalog_nav_locations, 0x5bd00f6a5c5cd26bu, NULL, protocol_catalog_nav_size_hints, protocol_catalog_nav_defaults,
    protocol_catalog_nav_type_metadata, NULL, 0};

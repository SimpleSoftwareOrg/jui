#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_nav_names[] = {97, 107, 133, 139, 186, 194, 200};
static const CatalogType protocol_catalog_nav_types[] = {{35, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {67, 1, 5, 6, 0, 0, 0, 0, 1, 0},
    {75, 1, 11, 3, 0, 0, 0, 0, 1, 1}, {82, 1, 14, 3, 0, 0, 0, 0, 2, 1}, {126, 1, 17, 5, 0, 0, 0, 0, 3, 1}, {157, 1, 22, 3, 0, 0, 0, 0, 4, 1},
    {214, 1, 25, 5, 0, 0, 0, 0, 5, 1}, {237, 1, 30, 4, 0, 0, 0, 0, 6, 1}};
static const CatalogProperty protocol_catalog_nav_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_array, 1, 0, 0, 1},
    {13, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {43, catalog_kind_dynamic_string, 1, 0, 0, 0}, {49, catalog_kind_enum, 8, 18, 59, 1}, {0, catalog_kind_string, 1, 0, 0, 2},
    {54, catalog_kind_dynamic_string, 0, 0, 0, 3}, {60, catalog_kind_action, 0, 0, 0, 4}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {113, catalog_kind_enum, 0, 0, 2, 1}, {121, catalog_kind_dynamic_boolean, 0, 0, 0, 2},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {147, catalog_kind_enum, 0, 2, 2, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {168, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {176, catalog_kind_enum, 8, 103, 2, 1}, {207, catalog_kind_enum, 0, 4, 3, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255},
    {28, catalog_kind_number, 0, 0, 0, 7}, {220, catalog_kind_dynamic_string, 1, 0, 0, 0}, {227, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {254, catalog_kind_boolean, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_nav_functions[] = {{262, catalog_kind_void, 5, 34, 2}, {271, catalog_kind_void, 5, 36, 0}};
static const CatalogLocation protocol_catalog_nav_locations[] = {{19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1},
    {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3},
    {19, catalog_kind_child_list, 2}};
static const uint16_t protocol_catalog_nav_size_hints[] = {0, 0, 0, 0, 0, 48, 80, 0, 256, 0, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_nav_defaults[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 249};
static const uint16_t protocol_catalog_nav_type_metadata[] = {0, 0, 277, 322, 366, 0, 0, 0};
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
    "NavItem" "\000"
    "NavBar" "\000"
    "NavigationRail" "\000"
    "permanent" "\000"
    "modal" "\000"
    "variant" "\000"
    "open" "\000"
    "Drawer" "\000"
    "slash" "\000"
    "chevron" "\000"
    "separator" "\000"
    "Breadcrumb" "\000"
    "current" "\000"
    "direction" "\000"
    "process" "\000"
    "error" "\000"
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
    protocol_catalog_nav_locations, 0x58d28a9ecd83a415u, NULL, protocol_catalog_nav_size_hints, protocol_catalog_nav_defaults,
    protocol_catalog_nav_type_metadata, NULL, 0};

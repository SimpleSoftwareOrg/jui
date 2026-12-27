#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_overlay_names[] = {45, 52, 67, 73, 79, 52, 130, 135, 143, 151, 32786, 59, 210};
static const CatalogType protocol_catalog_overlay_types[] = {{38, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {61, 1, 5, 5, 0, 0, 0, 0, 1, 1},
    {95, 1, 10, 4, 0, 0, 0, 0, 2, 1}, {114, 1, 14, 4, 0, 0, 0, 0, 3, 1}, {193, 1, 18, 7, 0, 0, 0, 0, 4, 0}, {199, 1, 25, 4, 0, 0, 0, 0, 4, 1},
    {245, 1, 29, 6, 0, 0, 0, 0, 5, 0}, {254, 1, 35, 2, 0, 0, 0, 0, 5, 1}};
static const CatalogProperty protocol_catalog_overlay_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {11, catalog_kind_boolean, 0, 0, 0, 2}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_boolean, 1, 0, 0, 1},
    {56, catalog_kind_enum, 0, 0, 2, 2}, {22, catalog_kind_child_list, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_boolean, 0, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {103, catalog_kind_dynamic_string, 1, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1},
    {108, catalog_kind_component_id, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7}, {122, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {157, catalog_kind_enum, 0, 6, 4, 1}, {6, catalog_kind_dynamic_boolean, 1, 0, 0, 2}, {165, catalog_kind_number, 0, 0, 0, 3},
    {174, catalog_kind_dynamic_string, 0, 0, 0, 4}, {186, catalog_kind_action, 0, 0, 0, 5}, {31, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_boolean, 0, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {204, catalog_kind_dynamic_string, 1, 0, 0, 0}, {219, catalog_kind_enum, 0, 10, 60, 1},
    {224, catalog_kind_dynamic_string, 0, 0, 0, 2}, {233, catalog_kind_boolean, 0, 0, 0, 3}, {186, catalog_kind_action, 1, 0, 0, 4},
    {31, catalog_kind_number, 0, 0, 0, 7}, {22, catalog_kind_child_list, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_overlay_locations[] = {{22, catalog_kind_child_list, 3}, {22, catalog_kind_child_list, 3},
    {22, catalog_kind_child_list, 2}, {108, catalog_kind_component_id, 2}, {22, catalog_kind_child_list, 2}, {22, catalog_kind_child_list, 0}};
static const CatalogBound protocol_catalog_overlay_bounds[] = {{21, 1, 0.0, 0.0}};
static const char protocol_catalog_overlay_strings[] =
    "title" "\000"
    "open" "\000"
    "persistent" "\000"
    "children" "\000"
    "weight" "\000"
    "Dialog" "\000"
    "bottom" "\000"
    "end" "\000"
    "side" "\000"
    "Sheet" "\000"
    "below" "\000"
    "above" "\000"
    "start" "\000"
    "placement" "\000"
    "Popover" "\000"
    "text" "\000"
    "child" "\000"
    "Tooltip" "\000"
    "message" "\000"
    "info" "\000"
    "success" "\000"
    "warning" "\000"
    "error" "\000"
    "variant" "\000"
    "duration" "\000"
    "actionLabel" "\000"
    "action" "\000"
    "Toast" "\000"
    "Menu" "\000"
    "label" "\000"
    "localBar" "\000"
    "icon" "\000"
    "shortcut" "\000"
    "destructive" "\000"
    "MenuItem" "\000"
    "ContextMenu" "\000"
    "";
const ProtocolCatalog protocol_catalog_overlay = {"io.github.simplesoftwareorg.jui.overlay.v1", "1.0", protocol_catalog_overlay_strings,
    protocol_catalog_overlay_names, protocol_catalog_overlay_types, protocol_catalog_overlay_properties, NULL, 8, 0, 4,
    protocol_catalog_overlay_locations, 0x93a000e6c1842032u, NULL, NULL, NULL, NULL, protocol_catalog_overlay_bounds, 1};

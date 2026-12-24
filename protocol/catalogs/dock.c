#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const CatalogType protocol_catalog_dock_types[] = {{69, 1, 0, 8, 0, 0, 0, 0, 0, 1}, {74, 1, 10, 1, 0, 0, 0, 0, 1, 0}};
static const CatalogProperty protocol_catalog_dock_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {7, catalog_kind_dynamic_string, 0, 0, 0, 1}, {14, catalog_kind_array, 7, 8, 2, 2}, {19, catalog_kind_dynamic_string_list, 0, 0, 0, 3},
    {25, catalog_kind_action, 0, 0, 0, 4}, {32, catalog_kind_dynamic_number, 0, 0, 0, 5}, {41, catalog_kind_child_list, 1, 0, 0, 255},
    {50, catalog_kind_number, 0, 0, 0, 7}, {57, catalog_kind_string, 1, 0, 0, 255}, {63, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {50, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_dock_locations[] = {{41, catalog_kind_child_list, 6}};
static const char protocol_catalog_dock_strings[] =
    "layout" "\000"
    "change" "\000"
    "tabs" "\000"
    "words" "\000"
    "action" "\000"
    "revision" "\000"
    "children" "\000"
    "weight" "\000"
    "value" "\000"
    "title" "\000"
    "Dock" "\000"
    "DockMark" "\000"
    "";
const ProtocolCatalog protocol_catalog_dock = {"io.github.simplesoftwareorg.jui.dock.v1", "1.0", protocol_catalog_dock_strings, NULL,
    protocol_catalog_dock_types, protocol_catalog_dock_properties, NULL, 2, 0, 6, protocol_catalog_dock_locations, 0x56d1e8a9a153019fu, NULL, NULL,
    NULL, NULL, NULL, 0};

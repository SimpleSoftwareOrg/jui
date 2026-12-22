#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_edit_names[] = {0, 5};
static const CatalogType protocol_catalog_edit_types[] = {{33, 1, 0, 3, 0, 0, 0, 0, 0, 1}};
static const CatalogProperty protocol_catalog_edit_properties[] = {{10, catalog_kind_enum, 1, 0, 2, 0},
    {20, catalog_kind_component_id, 1, 0, 0, 255}, {26, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogFunction protocol_catalog_edit_functions[] = {{0, catalog_kind_void, 5, 3, 0}, {5, catalog_kind_void, 5, 3, 0}};
static const CatalogLocation protocol_catalog_edit_locations[] = {{20, catalog_kind_component_id, 1}};
static const char protocol_catalog_edit_strings[] =
    "undo" "\000"
    "redo" "\000"
    "direction" "\000"
    "child" "\000"
    "weight" "\000"
    "HistoryButton" "\000"
    "";
const ProtocolCatalog protocol_catalog_edit = {"io.github.simplesoftwareorg.jui.edit.v1", "1.0", protocol_catalog_edit_strings,
    protocol_catalog_edit_names, protocol_catalog_edit_types, protocol_catalog_edit_properties, protocol_catalog_edit_functions, 1, 2, 4,
    protocol_catalog_edit_locations, 0x8a70c29d09153bbeu, NULL, NULL, NULL, NULL, NULL, 0};

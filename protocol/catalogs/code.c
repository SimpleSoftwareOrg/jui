#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const CatalogType protocol_catalog_code_types[] = {{62, 1, 0, 8, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty protocol_catalog_code_properties[] = {{0, catalog_kind_any, 1, 0, 0, 0}, {5, catalog_kind_any, 0, 0, 0, 1},
    {13, catalog_kind_dynamic_number, 0, 0, 0, 2}, {23, catalog_kind_dynamic_number, 0, 0, 0, 3}, {31, catalog_kind_dynamic_string, 1, 0, 0, 4},
    {37, catalog_kind_action, 0, 0, 0, 5}, {44, catalog_kind_action, 0, 0, 0, 6}, {55, catalog_kind_number, 0, 0, 0, 7}};
static const char protocol_catalog_code_strings[] =
    "rows" "\000"
    "remarks" "\000"
    "selection" "\000"
    "columns" "\000"
    "label" "\000"
    "action" "\000"
    "foldAction" "\000"
    "weight" "\000"
    "DiffView" "\000"
    "";
const ProtocolCatalog protocol_catalog_code = {"io.github.simplesoftwareorg.jui.code.v1", "1.0", protocol_catalog_code_strings, NULL,
    protocol_catalog_code_types, protocol_catalog_code_properties, NULL, 1, 0, 6, NULL, 0x662534fdb08279c0u, NULL, NULL, NULL, NULL, NULL, 0};

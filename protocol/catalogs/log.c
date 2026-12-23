#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_log_names[] = {26, 31};
static const CatalogType protocol_catalog_log_types[] = {{53, 1, 0, 6, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty protocol_catalog_log_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_boolean, 0, 0, 0, 1}, {17, catalog_kind_number, 0, 0, 0, 2}, {36, catalog_kind_enum, 0, 0, 2, 3},
    {41, catalog_kind_boolean, 0, 0, 0, 4}, {46, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogBound protocol_catalog_log_bounds[] = {{2, 1, 0.0, 0.0}};
static const char protocol_catalog_log_strings[] =
    "label" "\000"
    "followTail" "\000"
    "maxLines" "\000"
    "code" "\000"
    "body" "\000"
    "font" "\000"
    "diff" "\000"
    "weight" "\000"
    "LogView" "\000"
    "";
const ProtocolCatalog protocol_catalog_log = {"io.github.simplesoftwareorg.jui.log.v1", "1.0", protocol_catalog_log_strings,
    protocol_catalog_log_names, protocol_catalog_log_types, protocol_catalog_log_properties, NULL, 1, 0, 6, NULL, 0xd9a8b7dc7b1edb36u, NULL, NULL,
    NULL, NULL, protocol_catalog_log_bounds, 1};

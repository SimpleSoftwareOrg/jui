#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_table_names[] = {34, 39, 46, 128, 133, 140, 146, 151, 159, 175, 181, 188, 34, 175, 188, 263, 274, 34, 375,
    378, 34, 395, 402};
static const CatalogType protocol_catalog_table_types[] = {{107, 1, 0, 10, 0, 0, 0, 0, 0, 1}, {214, 1, 10, 8, 0, 0, 0, 0, 1, 0},
    {245, 1, 18, 5, 0, 0, 0, 0, 1, 0}, {299, 1, 23, 6, 0, 0, 0, 0, 1, 1}, {329, 1, 29, 4, 0, 0, 0, 0, 2, 1}, {416, 1, 33, 9, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_table_properties[] = {{0, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {5, catalog_kind_string, 0, 0, 0, 1}, {12, catalog_kind_dynamic_string, 0, 0, 0, 2}, {17, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {24, catalog_kind_dynamic_string_list, 0, 0, 0, 4}, {55, catalog_kind_enum, 0, 0, 3, 5}, {69, catalog_kind_action, 0, 0, 0, 6},
    {76, catalog_kind_dynamic_string, 0, 0, 0, 8}, {91, catalog_kind_child_list, 1, 0, 0, 255}, {100, catalog_kind_number, 0, 0, 0, 7},
    {116, catalog_kind_string, 1, 0, 0, 0}, {122, catalog_kind_dynamic_string, 0, 0, 0, 1}, {164, catalog_kind_enum, 0, 3, 6, 2},
    {169, catalog_kind_number, 0, 0, 0, 3}, {192, catalog_kind_enum, 0, 9, 3, 4}, {198, catalog_kind_enum, 0, 12, 3, 5},
    {205, catalog_kind_boolean, 0, 0, 0, 6}, {100, catalog_kind_number, 0, 0, 0, 7}, {225, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {230, catalog_kind_dynamic_number, 0, 0, 0, 1}, {239, catalog_kind_dynamic_number, 1, 0, 0, 2}, {69, catalog_kind_action, 0, 0, 0, 3},
    {100, catalog_kind_number, 0, 0, 0, 7}, {122, catalog_kind_dynamic_string, 0, 0, 0, 0}, {255, catalog_kind_number, 0, 0, 0, 1},
    {283, catalog_kind_enum, 0, 15, 2, 2}, {290, catalog_kind_boolean, 0, 0, 0, 3}, {91, catalog_kind_child_list, 1, 0, 0, 255},
    {100, catalog_kind_number, 0, 0, 0, 7}, {312, catalog_kind_dynamic_string, 1, 0, 0, 0}, {318, catalog_kind_number, 0, 0, 0, 1},
    {323, catalog_kind_component_id, 1, 0, 0, 255}, {100, catalog_kind_number, 0, 0, 0, 7}, {122, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {345, catalog_kind_dynamic_number, 1, 0, 0, 1}, {351, catalog_kind_number, 0, 0, 0, 2}, {361, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {368, catalog_kind_dynamic_string, 0, 0, 0, 4}, {383, catalog_kind_enum, 0, 17, 3, 5}, {389, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {409, catalog_kind_enum, 0, 20, 3, 8}, {100, catalog_kind_number, 0, 0, 0, 7}, {426, catalog_kind_string, 1, 0, 0, 0},
    {431, catalog_kind_dynamic_string, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_table_functions[] = {{440, catalog_kind_void, 5, 42, 2}};
static const CatalogLocation protocol_catalog_table_locations[] = {{91, catalog_kind_child_list, 8}, {91, catalog_kind_child_list, 4},
    {323, catalog_kind_component_id, 2}};
static const uint16_t protocol_catalog_table_size_hints[] = {0, 352, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_table_type_metadata[] = {451, 0, 507, 0, 0, 0};
static const CatalogBound protocol_catalog_table_bounds[] = {{13, 1, 24.0, 0.0}, {24, 1, 1.0, 0.0}, {30, 1, 1.0, 0.0}, {35, 1, 0.0, 0.0}};
static const char protocol_catalog_table_strings[] =
    "rows" "\000"
    "rowKey" "\000"
    "sort" "\000"
    "filter" "\000"
    "selection" "\000"
    "none" "\000"
    "single" "\000"
    "multiple" "\000"
    "selectionMode" "\000"
    "action" "\000"
    "selectAllLabel" "\000"
    "children" "\000"
    "weight" "\000"
    "DataGrid" "\000"
    "field" "\000"
    "title" "\000"
    "text" "\000"
    "number" "\000"
    "money" "\000"
    "date" "\000"
    "boolean" "\000"
    "enum" "\000"
    "type" "\000"
    "width" "\000"
    "start" "\000"
    "center" "\000"
    "end" "\000"
    "align" "\000"
    "pinned" "\000"
    "editable" "\000"
    "DataColumn" "\000"
    "page" "\000"
    "pageSize" "\000"
    "total" "\000"
    "DataPager" "\000"
    "columns" "\000"
    "horizontal" "\000"
    "vertical" "\000"
    "layout" "\000"
    "bordered" "\000"
    "Descriptions" "\000"
    "label" "\000"
    "span" "\000"
    "child" "\000"
    "DescriptionItem" "\000"
    "value" "\000"
    "precision" "\000"
    "prefix" "\000"
    "suffix" "\000"
    "up" "\000"
    "down" "\000"
    "trend" "\000"
    "since" "\000"
    "passed" "\000"
    "failed" "\000"
    "status" "\000"
    "Statistic" "\000"
    "grid" "\000"
    "fileName" "\000"
    "exportCsv" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":352}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":32}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_table = {"io.github.simplesoftwareorg.jui.table.v1", "1.0", protocol_catalog_table_strings,
    protocol_catalog_table_names, protocol_catalog_table_types, protocol_catalog_table_properties, protocol_catalog_table_functions, 6, 1, 4,
    protocol_catalog_table_locations, 0x0eb5b26bb865abb0u, NULL, protocol_catalog_table_size_hints, NULL, protocol_catalog_table_type_metadata,
    protocol_catalog_table_bounds, 4};

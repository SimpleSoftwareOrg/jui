#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_table_names[] = {34, 39, 46, 149, 154, 161, 167, 172, 180, 196, 202, 209, 34, 196, 209, 34, 400, 403, 34, 420,
    427};
static const CatalogType protocol_catalog_table_types[] = {{128, 1, 0, 12, 0, 0, 0, 0, 0, 1}, {259, 1, 12, 11, 0, 0, 0, 0, 1, 0},
    {290, 1, 23, 5, 0, 0, 0, 0, 1, 0}, {324, 1, 28, 6, 0, 0, 0, 0, 1, 1}, {354, 1, 34, 4, 0, 0, 0, 0, 2, 1}, {441, 1, 38, 9, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_table_properties[] = {{0, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {5, catalog_kind_string, 0, 0, 0, 1}, {12, catalog_kind_dynamic_string, 0, 0, 0, 2}, {17, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {24, catalog_kind_dynamic_string_list, 0, 0, 0, 4}, {55, catalog_kind_enum, 0, 0, 3, 5}, {69, catalog_kind_action, 0, 0, 0, 6},
    {76, catalog_kind_dynamic_string, 0, 0, 0, 8}, {91, catalog_kind_dynamic_string, 0, 0, 0, 9}, {101, catalog_kind_dynamic_string, 0, 0, 0, 10},
    {112, catalog_kind_child_list, 1, 0, 0, 255}, {121, catalog_kind_number, 0, 0, 0, 7}, {137, catalog_kind_string, 1, 0, 0, 0},
    {143, catalog_kind_dynamic_string, 0, 0, 0, 1}, {185, catalog_kind_enum, 0, 3, 6, 2}, {190, catalog_kind_number, 0, 0, 0, 3},
    {213, catalog_kind_enum, 0, 9, 3, 4}, {219, catalog_kind_enum, 0, 12, 3, 5}, {226, catalog_kind_string, 0, 0, 0, 6},
    {235, catalog_kind_number, 0, 0, 0, 8}, {244, catalog_kind_number, 0, 0, 0, 9}, {253, catalog_kind_string, 0, 0, 0, 10},
    {121, catalog_kind_number, 0, 0, 0, 7}, {270, catalog_kind_dynamic_number, 1, 0, 0, 0}, {275, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {284, catalog_kind_dynamic_number, 1, 0, 0, 2}, {69, catalog_kind_action, 0, 0, 0, 3}, {121, catalog_kind_number, 0, 0, 0, 7},
    {143, catalog_kind_dynamic_string, 0, 0, 0, 0}, {300, catalog_kind_number, 0, 0, 0, 1}, {308, catalog_kind_enum, 8, 106, 2, 2},
    {315, catalog_kind_boolean, 0, 0, 0, 3}, {112, catalog_kind_child_list, 1, 0, 0, 255}, {121, catalog_kind_number, 0, 0, 0, 7},
    {337, catalog_kind_dynamic_string, 1, 0, 0, 0}, {343, catalog_kind_number, 0, 0, 0, 1}, {348, catalog_kind_component_id, 1, 0, 0, 255},
    {121, catalog_kind_number, 0, 0, 0, 7}, {143, catalog_kind_dynamic_string, 0, 0, 0, 0}, {370, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {376, catalog_kind_number, 0, 0, 0, 2}, {386, catalog_kind_dynamic_string, 0, 0, 0, 3}, {393, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {408, catalog_kind_enum, 0, 15, 3, 5}, {414, catalog_kind_dynamic_number, 0, 0, 0, 6}, {434, catalog_kind_enum, 0, 18, 3, 8},
    {121, catalog_kind_number, 0, 0, 0, 7}, {451, catalog_kind_string, 1, 0, 0, 0}, {456, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {370, catalog_kind_dynamic_number, 1, 0, 0, 0}, {226, catalog_kind_dynamic_string, 1, 0, 0, 1}, {475, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {484, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_table_functions[] = {{465, catalog_kind_void, 5, 47, 2}, {493, catalog_kind_string, 5, 49, 4}};
static const CatalogLocation protocol_catalog_table_locations[] = {{112, catalog_kind_child_list, 10}, {112, catalog_kind_child_list, 4},
    {348, catalog_kind_component_id, 2}};
static const uint16_t protocol_catalog_table_size_hints[] = {0, 352, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_table_type_metadata[] = {511, 0, 567, 0, 0, 0};
static const CatalogBound protocol_catalog_table_bounds[] = {{15, 1, 24.0, 0.0}, {19, 1, 24.0, 0.0}, {20, 3, 1.0, 9.0}, {29, 1, 1.0, 0.0},
    {35, 1, 1.0, 0.0}, {40, 3, 0.0, 15.0}};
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
    "emptyText" "\000"
    "resizeHint" "\000"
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
    "currency" "\000"
    "minWidth" "\000"
    "priority" "\000"
    "line2" "\000"
    "DataColumn" "\000"
    "page" "\000"
    "pageSize" "\000"
    "total" "\000"
    "DataPager" "\000"
    "columns" "\000"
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
    "decimals" "\000"
    "grouping" "\000"
    "formatMinorUnits" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":352}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":32}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_table = {"io.github.simplesoftwareorg.jui.table.v1", "1.0", protocol_catalog_table_strings,
    protocol_catalog_table_names, protocol_catalog_table_types, protocol_catalog_table_properties, protocol_catalog_table_functions, 6, 2, 4,
    protocol_catalog_table_locations, 0x7405cc49c11a2ddbu, NULL, protocol_catalog_table_size_hints, NULL, protocol_catalog_table_type_metadata,
    protocol_catalog_table_bounds, 6};

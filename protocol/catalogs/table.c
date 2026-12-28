#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_table_names[] = {34, 39, 46, 138, 143, 150, 156, 161, 169, 185, 191, 198, 34, 185, 198, 34, 389, 392, 34, 409,
    416};
static const CatalogType protocol_catalog_table_types[] = {{117, 1, 0, 11, 0, 0, 0, 0, 0, 1}, {248, 1, 11, 11, 0, 0, 0, 0, 1, 0},
    {279, 1, 22, 5, 0, 0, 0, 0, 1, 0}, {313, 1, 27, 6, 0, 0, 0, 0, 1, 1}, {343, 1, 33, 4, 0, 0, 0, 0, 2, 1}, {430, 1, 37, 9, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_table_properties[] = {{0, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {5, catalog_kind_string, 0, 0, 0, 1}, {12, catalog_kind_dynamic_string, 0, 0, 0, 2}, {17, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {24, catalog_kind_dynamic_string_list, 0, 0, 0, 4}, {55, catalog_kind_enum, 0, 0, 3, 5}, {69, catalog_kind_action, 0, 0, 0, 6},
    {76, catalog_kind_dynamic_string, 0, 0, 0, 8}, {91, catalog_kind_dynamic_string, 0, 0, 0, 9}, {101, catalog_kind_child_list, 1, 0, 0, 255},
    {110, catalog_kind_number, 0, 0, 0, 7}, {126, catalog_kind_string, 1, 0, 0, 0}, {132, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {174, catalog_kind_enum, 0, 3, 6, 2}, {179, catalog_kind_number, 0, 0, 0, 3}, {202, catalog_kind_enum, 0, 9, 3, 4},
    {208, catalog_kind_enum, 0, 12, 3, 5}, {215, catalog_kind_string, 0, 0, 0, 6}, {224, catalog_kind_number, 0, 0, 0, 8},
    {233, catalog_kind_number, 0, 0, 0, 9}, {242, catalog_kind_string, 0, 0, 0, 10}, {110, catalog_kind_number, 0, 0, 0, 7},
    {259, catalog_kind_dynamic_number, 1, 0, 0, 0}, {264, catalog_kind_dynamic_number, 0, 0, 0, 1}, {273, catalog_kind_dynamic_number, 1, 0, 0, 2},
    {69, catalog_kind_action, 0, 0, 0, 3}, {110, catalog_kind_number, 0, 0, 0, 7}, {132, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {289, catalog_kind_number, 0, 0, 0, 1}, {297, catalog_kind_enum, 8, 106, 2, 2}, {304, catalog_kind_boolean, 0, 0, 0, 3},
    {101, catalog_kind_child_list, 1, 0, 0, 255}, {110, catalog_kind_number, 0, 0, 0, 7}, {326, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {332, catalog_kind_number, 0, 0, 0, 1}, {337, catalog_kind_component_id, 1, 0, 0, 255}, {110, catalog_kind_number, 0, 0, 0, 7},
    {132, catalog_kind_dynamic_string, 0, 0, 0, 0}, {359, catalog_kind_dynamic_number, 1, 0, 0, 1}, {365, catalog_kind_number, 0, 0, 0, 2},
    {375, catalog_kind_dynamic_string, 0, 0, 0, 3}, {382, catalog_kind_dynamic_string, 0, 0, 0, 4}, {397, catalog_kind_enum, 0, 15, 3, 5},
    {403, catalog_kind_dynamic_number, 0, 0, 0, 6}, {423, catalog_kind_enum, 0, 18, 3, 8}, {110, catalog_kind_number, 0, 0, 0, 7},
    {440, catalog_kind_string, 1, 0, 0, 0}, {445, catalog_kind_dynamic_string, 0, 0, 0, 1}, {359, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {215, catalog_kind_dynamic_string, 1, 0, 0, 1}, {464, catalog_kind_dynamic_number, 0, 0, 0, 2}, {473, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_table_functions[] = {{454, catalog_kind_void, 5, 46, 2}, {482, catalog_kind_string, 5, 48, 4}};
static const CatalogLocation protocol_catalog_table_locations[] = {{101, catalog_kind_child_list, 9}, {101, catalog_kind_child_list, 4},
    {337, catalog_kind_component_id, 2}};
static const uint16_t protocol_catalog_table_size_hints[] = {0, 352, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_table_type_metadata[] = {500, 0, 556, 0, 0, 0};
static const CatalogBound protocol_catalog_table_bounds[] = {{14, 1, 24.0, 0.0}, {18, 1, 24.0, 0.0}, {19, 3, 1.0, 9.0}, {28, 1, 1.0, 0.0},
    {34, 1, 1.0, 0.0}, {39, 3, 0.0, 15.0}};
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
    protocol_catalog_table_locations, 0x816bfaa864ef5db3u, NULL, protocol_catalog_table_size_hints, NULL, protocol_catalog_table_type_metadata,
    protocol_catalog_table_bounds, 6};

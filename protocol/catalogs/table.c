#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_table_names[] = {34, 39, 46, 113, 118, 125, 131, 136, 144, 160, 166, 173, 34, 160, 173, 248, 259, 34, 360,
    363};
static const CatalogType protocol_catalog_table_types[] = {{92, 1, 0, 9, 0, 0, 0, 0, 0, 1}, {199, 1, 9, 8, 0, 0, 0, 0, 1, 0},
    {230, 1, 17, 5, 0, 0, 0, 0, 1, 0}, {284, 1, 22, 6, 0, 0, 0, 0, 1, 1}, {314, 1, 28, 4, 0, 0, 0, 0, 2, 1}, {380, 1, 32, 8, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_table_properties[] = {{0, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {5, catalog_kind_string, 0, 0, 0, 1}, {12, catalog_kind_dynamic_string, 0, 0, 0, 2}, {17, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {24, catalog_kind_dynamic_string_list, 0, 0, 0, 4}, {55, catalog_kind_enum, 0, 0, 3, 5}, {69, catalog_kind_action, 0, 0, 0, 6},
    {76, catalog_kind_child_list, 1, 0, 0, 255}, {85, catalog_kind_number, 0, 0, 0, 7}, {101, catalog_kind_string, 1, 0, 0, 0},
    {107, catalog_kind_dynamic_string, 0, 0, 0, 1}, {149, catalog_kind_enum, 0, 3, 6, 2}, {154, catalog_kind_number, 0, 0, 0, 3},
    {177, catalog_kind_enum, 0, 9, 3, 4}, {183, catalog_kind_enum, 0, 12, 3, 5}, {190, catalog_kind_boolean, 0, 0, 0, 6},
    {85, catalog_kind_number, 0, 0, 0, 7}, {210, catalog_kind_dynamic_number, 1, 0, 0, 0}, {215, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {224, catalog_kind_dynamic_number, 1, 0, 0, 2}, {69, catalog_kind_action, 0, 0, 0, 3}, {85, catalog_kind_number, 0, 0, 0, 7},
    {107, catalog_kind_dynamic_string, 0, 0, 0, 0}, {240, catalog_kind_number, 0, 0, 0, 1}, {268, catalog_kind_enum, 0, 15, 2, 2},
    {275, catalog_kind_boolean, 0, 0, 0, 3}, {76, catalog_kind_child_list, 1, 0, 0, 255}, {85, catalog_kind_number, 0, 0, 0, 7},
    {297, catalog_kind_dynamic_string, 1, 0, 0, 0}, {303, catalog_kind_number, 0, 0, 0, 1}, {308, catalog_kind_component_id, 1, 0, 0, 255},
    {85, catalog_kind_number, 0, 0, 0, 7}, {107, catalog_kind_dynamic_string, 0, 0, 0, 0}, {330, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {336, catalog_kind_number, 0, 0, 0, 2}, {346, catalog_kind_dynamic_string, 0, 0, 0, 3}, {353, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {368, catalog_kind_enum, 0, 17, 3, 5}, {374, catalog_kind_dynamic_number, 0, 0, 0, 6}, {85, catalog_kind_number, 0, 0, 0, 7},
    {390, catalog_kind_string, 1, 0, 0, 0}, {395, catalog_kind_dynamic_string, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_table_functions[] = {{404, catalog_kind_void, 5, 40, 2}};
static const CatalogLocation protocol_catalog_table_locations[] = {{76, catalog_kind_child_list, 7}, {76, catalog_kind_child_list, 4},
    {308, catalog_kind_component_id, 2}};
static const uint16_t protocol_catalog_table_size_hints[] = {0, 352, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_table_type_metadata[] = {415, 0, 471, 0, 0, 0};
static const CatalogBound protocol_catalog_table_bounds[] = {{12, 1, 24.0, 0.0}, {23, 1, 1.0, 0.0}, {29, 1, 1.0, 0.0}, {34, 1, 0.0, 0.0}};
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
    "Statistic" "\000"
    "grid" "\000"
    "fileName" "\000"
    "exportCsv" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":352}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":32}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_table = {"io.github.simplesoftwareorg.jui.table.v1", "1.0", protocol_catalog_table_strings,
    protocol_catalog_table_names, protocol_catalog_table_types, protocol_catalog_table_properties, protocol_catalog_table_functions, 6, 1, 4,
    protocol_catalog_table_locations, 0x67db6c9527602805u, NULL, protocol_catalog_table_size_hints, NULL, protocol_catalog_table_type_metadata,
    protocol_catalog_table_bounds, 4};

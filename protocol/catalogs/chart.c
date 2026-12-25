#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_chart_names[] = {15, 20, 25, 31, 36, 40, 45, 52, 60, 244, 250, 258};
static const CatalogType protocol_catalog_chart_types[] = {{80, 1, 0, 5, 0, 0, 0, 0, 0, 0}, {132, 1, 5, 8, 0, 0, 0, 0, 0, 1},
    {150, 1, 13, 7, 0, 0, 0, 0, 1, 1}, {165, 1, 20, 6, 0, 0, 0, 0, 2, 0}, {174, 1, 26, 4, 0, 0, 0, 0, 2, 1}, {218, 1, 30, 7, 0, 0, 0, 0, 3, 0},
    {273, 1, 37, 7, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_chart_properties[] = {{0, catalog_kind_any, 1, 0, 0, 0}, {7, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {13, catalog_kind_any, 0, 0, 0, 2}, {67, catalog_kind_enum, 0, 0, 9, 3}, {73, catalog_kind_number, 0, 0, 0, 7},
    {87, catalog_kind_dynamic_string_list, 0, 0, 0, 0}, {94, catalog_kind_dynamic_boolean, 0, 0, 0, 1}, {99, catalog_kind_number, 0, 0, 0, 2},
    {108, catalog_kind_dynamic_number, 0, 0, 0, 3}, {112, catalog_kind_dynamic_number, 0, 0, 0, 4}, {116, catalog_kind_number, 0, 0, 0, 5},
    {123, catalog_kind_child_list, 1, 0, 0, 255}, {73, catalog_kind_number, 0, 0, 0, 7}, {87, catalog_kind_dynamic_string_list, 0, 0, 0, 0},
    {142, catalog_kind_dynamic_boolean, 0, 0, 0, 1}, {99, catalog_kind_number, 0, 0, 0, 2}, {112, catalog_kind_dynamic_number, 0, 0, 0, 3},
    {116, catalog_kind_number, 0, 0, 0, 4}, {123, catalog_kind_child_list, 1, 0, 0, 255}, {73, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_any, 1, 0, 0, 0}, {87, catalog_kind_dynamic_string_list, 0, 0, 0, 1}, {159, catalog_kind_dynamic_boolean, 0, 0, 0, 2},
    {99, catalog_kind_number, 0, 0, 0, 3}, {116, catalog_kind_number, 0, 0, 0, 4}, {73, catalog_kind_number, 0, 0, 0, 7},
    {99, catalog_kind_number, 0, 0, 0, 0}, {116, catalog_kind_number, 0, 0, 0, 1}, {123, catalog_kind_child_list, 1, 0, 0, 255},
    {73, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_any, 1, 0, 0, 0}, {187, catalog_kind_number, 1, 0, 0, 1},
    {195, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {205, catalog_kind_dynamic_string_list, 0, 0, 0, 3}, {99, catalog_kind_number, 0, 0, 0, 4},
    {116, catalog_kind_number, 0, 0, 0, 5}, {73, catalog_kind_number, 0, 0, 0, 7}, {226, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {7, catalog_kind_dynamic_string, 0, 0, 0, 1}, {99, catalog_kind_number, 0, 0, 0, 2}, {232, catalog_kind_dynamic_number, 0, 0, 0, 3},
    {238, catalog_kind_any, 0, 0, 0, 4}, {266, catalog_kind_enum, 0, 9, 3, 5}, {73, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_chart_locations[] = {{123, catalog_kind_child_list, 6}, {123, catalog_kind_child_list, 5},
    {123, catalog_kind_child_list, 2}};
static const uint16_t protocol_catalog_chart_size_hints[] = {0, 0, 0, 200, 0, 200, 0, 200, 0, 200, 0, 200, 0, 0};
static const uint16_t protocol_catalog_chart_type_metadata[] = {0, 278, 278, 278, 278, 278, 0};
static const CatalogBound protocol_catalog_chart_bounds[] = {{7, 3, 0.0, 15.0}, {15, 3, 0.0, 15.0}, {23, 3, 0.0, 15.0}, {26, 3, 0.0, 15.0},
    {34, 3, 0.0, 15.0}, {39, 3, 0.0, 15.0}};
static const char protocol_catalog_chart_strings[] =
    "values" "\000"
    "label" "\000"
    "x" "\000"
    "auto" "\000"
    "blue" "\000"
    "green" "\000"
    "gold" "\000"
    "red" "\000"
    "cyan" "\000"
    "purple" "\000"
    "magenta" "\000"
    "orange" "\000"
    "color" "\000"
    "weight" "\000"
    "Series" "\000"
    "labels" "\000"
    "area" "\000"
    "decimals" "\000"
    "min" "\000"
    "max" "\000"
    "height" "\000"
    "children" "\000"
    "LineChart" "\000"
    "stacked" "\000"
    "BarChart" "\000"
    "donut" "\000"
    "PieChart" "\000"
    "ScatterChart" "\000"
    "columns" "\000"
    "rowLabels" "\000"
    "columnLabels" "\000"
    "HeatMap" "\000"
    "value" "\000"
    "delta" "\000"
    "trend" "\000"
    "plain" "\000"
    "compact" "\000"
    "percent" "\000"
    "format" "\000"
    "Kpi" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":200}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_chart = {"io.github.simplesoftwareorg.jui.chart.v1", "1.0", protocol_catalog_chart_strings,
    protocol_catalog_chart_names, protocol_catalog_chart_types, protocol_catalog_chart_properties, NULL, 7, 0, 4, protocol_catalog_chart_locations,
    0x0d0774c2ad6d9934u, NULL, protocol_catalog_chart_size_hints, NULL, protocol_catalog_chart_type_metadata, protocol_catalog_chart_bounds, 6};

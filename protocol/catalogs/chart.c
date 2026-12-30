#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_chart_names[] = {15, 20, 25, 31, 36, 40, 45, 52, 60, 265, 271, 279};
static const CatalogType protocol_catalog_chart_types[] = {{101, 1, 0, 7, 0, 0, 0, 0, 0, 0}, {153, 1, 7, 8, 0, 0, 0, 0, 0, 1},
    {171, 1, 15, 7, 0, 0, 0, 0, 1, 1}, {186, 1, 22, 8, 0, 0, 0, 0, 2, 0}, {195, 1, 30, 4, 0, 0, 0, 0, 2, 1}, {239, 1, 34, 7, 0, 0, 0, 0, 3, 0},
    {294, 1, 41, 7, 0, 0, 0, 0, 3, 0}};
static const CatalogProperty protocol_catalog_chart_properties[] = {{0, catalog_kind_any, 1, 0, 0, 0}, {7, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {13, catalog_kind_any, 0, 0, 0, 2}, {67, catalog_kind_enum, 0, 0, 9, 3}, {73, catalog_kind_any, 0, 0, 0, 4},
    {81, catalog_kind_dynamic_string, 0, 0, 0, 5}, {94, catalog_kind_number, 0, 0, 0, 7}, {108, catalog_kind_dynamic_string_list, 0, 0, 0, 0},
    {115, catalog_kind_dynamic_boolean, 0, 0, 0, 1}, {120, catalog_kind_number, 0, 0, 0, 2}, {129, catalog_kind_dynamic_number, 0, 0, 0, 3},
    {133, catalog_kind_dynamic_number, 0, 0, 0, 4}, {137, catalog_kind_number, 0, 0, 0, 5}, {144, catalog_kind_child_list, 1, 0, 0, 255},
    {94, catalog_kind_number, 0, 0, 0, 7}, {108, catalog_kind_dynamic_string_list, 0, 0, 0, 0}, {163, catalog_kind_dynamic_boolean, 0, 0, 0, 1},
    {120, catalog_kind_number, 0, 0, 0, 2}, {133, catalog_kind_dynamic_number, 0, 0, 0, 3}, {137, catalog_kind_number, 0, 0, 0, 4},
    {144, catalog_kind_child_list, 1, 0, 0, 255}, {94, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_any, 1, 0, 0, 0},
    {108, catalog_kind_dynamic_string_list, 0, 0, 0, 1}, {180, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {120, catalog_kind_number, 0, 0, 0, 3},
    {137, catalog_kind_number, 0, 0, 0, 4}, {73, catalog_kind_any, 0, 0, 0, 5}, {81, catalog_kind_dynamic_string, 0, 0, 0, 6},
    {94, catalog_kind_number, 0, 0, 0, 7}, {120, catalog_kind_number, 0, 0, 0, 0}, {137, catalog_kind_number, 0, 0, 0, 1},
    {144, catalog_kind_child_list, 1, 0, 0, 255}, {94, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_any, 1, 0, 0, 0},
    {208, catalog_kind_number, 1, 0, 0, 1}, {216, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {226, catalog_kind_dynamic_string_list, 0, 0, 0, 3},
    {120, catalog_kind_number, 0, 0, 0, 4}, {137, catalog_kind_number, 0, 0, 0, 5}, {94, catalog_kind_number, 0, 0, 0, 7},
    {247, catalog_kind_dynamic_number, 1, 0, 0, 0}, {7, catalog_kind_dynamic_string, 0, 0, 0, 1}, {120, catalog_kind_number, 0, 0, 0, 2},
    {253, catalog_kind_dynamic_number, 0, 0, 0, 3}, {259, catalog_kind_any, 0, 0, 0, 4}, {287, catalog_kind_enum, 0, 9, 3, 5},
    {94, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_chart_locations[] = {{144, catalog_kind_child_list, 6}, {144, catalog_kind_child_list, 5},
    {144, catalog_kind_child_list, 2}};
static const uint16_t protocol_catalog_chart_size_hints[] = {0, 0, 0, 200, 0, 200, 0, 200, 0, 200, 0, 200, 0, 0};
static const uint16_t protocol_catalog_chart_type_metadata[] = {0, 299, 299, 299, 299, 299, 0};
static const CatalogBound protocol_catalog_chart_bounds[] = {{9, 3, 0.0, 15.0}, {17, 3, 0.0, 15.0}, {25, 3, 0.0, 15.0}, {30, 3, 0.0, 15.0},
    {38, 3, 0.0, 15.0}, {43, 3, 0.0, 15.0}};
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
    "unknown" "\000"
    "unknownLabel" "\000"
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
    0x5298238c2ab093d8u, NULL, protocol_catalog_chart_size_hints, NULL, protocol_catalog_chart_type_metadata, protocol_catalog_chart_bounds, 6};

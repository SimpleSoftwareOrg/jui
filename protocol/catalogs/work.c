#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_work_names[] = {0, 5, 14, 21, 29, 35, 42, 47, 52, 60, 68, 75};
static const CatalogType protocol_catalog_work_types[] = {{158, 1, 0, 13, 0, 0, 0, 0, 0, 0}, {172, 1, 13, 3, 0, 0, 0, 0, 0, 0},
    {192, 1, 16, 8, 0, 0, 0, 0, 0, 0}, {216, 1, 24, 6, 0, 0, 0, 0, 0, 0}, {254, 1, 30, 6, 0, 0, 0, 0, 0, 0}, {315, 1, 36, 10, 0, 0, 0, 0, 0, 0},
    {342, 1, 46, 7, 0, 0, 0, 0, 0, 0}, {360, 1, 55, 3, 0, 0, 0, 0, 0, 1}, {389, 1, 58, 6, 0, 0, 0, 0, 1, 0}};
static const CatalogProperty protocol_catalog_work_properties[] = {{80, catalog_kind_dynamic_enum, 0, 0, 12, 0},
    {85, catalog_kind_dynamic_enum, 8, 2, 5, 1}, {90, catalog_kind_dynamic_string, 1, 0, 0, 2}, {96, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {101, catalog_kind_dynamic_string, 0, 0, 0, 4}, {107, catalog_kind_dynamic_string, 0, 0, 0, 5}, {112, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {118, catalog_kind_dynamic_number, 0, 0, 0, 8}, {124, catalog_kind_dynamic_number, 0, 0, 0, 9}, {128, catalog_kind_dynamic_boolean, 0, 0, 0, 10},
    {137, catalog_kind_dynamic_string, 0, 0, 0, 11}, {144, catalog_kind_action, 0, 0, 0, 12}, {151, catalog_kind_number, 0, 0, 0, 7},
    {167, catalog_kind_dynamic_string, 1, 0, 0, 0}, {85, catalog_kind_dynamic_enum, 8, 2, 5, 1}, {151, catalog_kind_number, 0, 0, 0, 7},
    {101, catalog_kind_dynamic_string, 1, 0, 0, 0}, {118, catalog_kind_dynamic_number, 0, 0, 0, 1}, {124, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {178, catalog_kind_dynamic_number, 0, 0, 0, 3}, {183, catalog_kind_dynamic_number, 0, 0, 0, 4}, {167, catalog_kind_dynamic_string, 0, 0, 0, 5},
    {85, catalog_kind_dynamic_enum, 8, 2, 5, 6}, {151, catalog_kind_number, 0, 0, 0, 7}, {200, catalog_kind_any, 1, 0, 0, 0},
    {207, catalog_kind_dynamic_number, 0, 0, 0, 1}, {211, catalog_kind_dynamic_number, 0, 0, 0, 2}, {101, catalog_kind_dynamic_string, 1, 0, 0, 3},
    {85, catalog_kind_dynamic_enum, 8, 2, 5, 4}, {151, catalog_kind_number, 0, 0, 0, 7}, {226, catalog_kind_any, 1, 0, 0, 0},
    {231, catalog_kind_dynamic_string, 0, 0, 0, 1}, {101, catalog_kind_dynamic_string, 1, 0, 0, 2}, {144, catalog_kind_action, 0, 0, 0, 3},
    {241, catalog_kind_action, 0, 0, 0, 4}, {151, catalog_kind_number, 0, 0, 0, 7}, {263, catalog_kind_dynamic_boolean, 1, 0, 0, 0},
    {268, catalog_kind_dynamic_string, 0, 0, 0, 1}, {226, catalog_kind_any, 1, 0, 0, 2}, {274, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {286, catalog_kind_dynamic_string, 0, 0, 0, 4}, {101, catalog_kind_dynamic_string, 1, 0, 0, 5}, {144, catalog_kind_action, 0, 0, 0, 6},
    {296, catalog_kind_action, 0, 0, 0, 8}, {308, catalog_kind_dynamic_string, 0, 0, 0, 9}, {151, catalog_kind_number, 0, 0, 0, 7},
    {323, catalog_kind_array, 7, 53, 2, 0}, {226, catalog_kind_any, 1, 0, 0, 1}, {329, catalog_kind_dynamic_string, 1, 0, 0, 2},
    {336, catalog_kind_dynamic_string_list, 0, 0, 0, 3}, {101, catalog_kind_dynamic_string, 1, 0, 0, 4}, {144, catalog_kind_action, 0, 0, 0, 5},
    {151, catalog_kind_number, 0, 0, 0, 7}, {118, catalog_kind_string, 1, 0, 0, 255}, {90, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {101, catalog_kind_dynamic_string, 1, 0, 0, 0}, {351, catalog_kind_child_list, 1, 0, 0, 255}, {151, catalog_kind_number, 0, 0, 0, 7},
    {369, catalog_kind_dynamic_number, 0, 0, 0, 0}, {376, catalog_kind_dynamic_number, 0, 0, 0, 1}, {85, catalog_kind_dynamic_enum, 8, 2, 5, 2},
    {382, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {167, catalog_kind_dynamic_string, 1, 0, 0, 4}, {151, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_work_locations[] = {{351, catalog_kind_child_list, 1}};
static const char protocol_catalog_work_strings[] =
    "none" "\000"
    "question" "\000"
    "review" "\000"
    "waiting" "\000"
    "stuck" "\000"
    "failed" "\000"
    "done" "\000"
    "info" "\000"
    "account" "\000"
    "machine" "\000"
    "folder" "\000"
    "item" "\000"
    "sign" "\000"
    "tone" "\000"
    "title" "\000"
    "note" "\000"
    "label" "\000"
    "time" "\000"
    "count" "\000"
    "value" "\000"
    "due" "\000"
    "selected" "\000"
    "spoken" "\000"
    "action" "\000"
    "weight" "\000"
    "StateRow" "\000"
    "text" "\000"
    "Badge" "\000"
    "goal" "\000"
    "forecast" "\000"
    "PaceBar" "\000"
    "values" "\000"
    "low" "\000"
    "high" "\000"
    "Sparkline" "\000"
    "rows" "\000"
    "selection" "\000"
    "toggleAction" "\000"
    "TreeList" "\000"
    "open" "\000"
    "query" "\000"
    "placeholder" "\000"
    "emptyText" "\000"
    "queryAction" "\000"
    "chosen" "\000"
    "Palette" "\000"
    "lists" "\000"
    "change" "\000"
    "words" "\000"
    "MoveList" "\000"
    "children" "\000"
    "SplitBar" "\000"
    "length" "\000"
    "start" "\000"
    "framed" "\000"
    "SplitPart" "\000"
    "";
const ProtocolCatalog protocol_catalog_work = {"io.github.simplesoftwareorg.jui.work.v1", "1.0", protocol_catalog_work_strings,
    protocol_catalog_work_names, protocol_catalog_work_types, protocol_catalog_work_properties, NULL, 9, 0, 6, protocol_catalog_work_locations,
    0xa638c09899c69b75u, NULL, NULL, NULL, NULL, NULL, 0};

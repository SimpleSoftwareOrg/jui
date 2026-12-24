#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_work_names[] = {0, 5, 14, 21, 29, 35, 42, 47, 52, 60, 68, 75, 85, 91, 98, 106, 114};
static const CatalogType protocol_catalog_work_types[] = {{193, 1, 0, 13, 0, 0, 0, 0, 0, 0}, {207, 1, 13, 3, 0, 0, 0, 0, 0, 0},
    {227, 1, 16, 8, 0, 0, 0, 0, 0, 0}, {251, 1, 24, 6, 0, 0, 0, 0, 0, 0}, {289, 1, 30, 6, 0, 0, 0, 0, 0, 0}, {343, 1, 36, 9, 0, 0, 0, 0, 0, 0},
    {370, 1, 45, 7, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty protocol_catalog_work_properties[] = {{80, catalog_kind_dynamic_enum, 0, 0, 12, 0},
    {120, catalog_kind_dynamic_enum, 0, 12, 5, 1}, {125, catalog_kind_dynamic_string, 1, 0, 0, 2}, {131, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {136, catalog_kind_dynamic_string, 0, 0, 0, 4}, {142, catalog_kind_dynamic_string, 0, 0, 0, 5}, {147, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {153, catalog_kind_dynamic_number, 0, 0, 0, 8}, {159, catalog_kind_dynamic_number, 0, 0, 0, 9}, {163, catalog_kind_dynamic_boolean, 0, 0, 0, 10},
    {172, catalog_kind_dynamic_string, 0, 0, 0, 11}, {179, catalog_kind_action, 0, 0, 0, 12}, {186, catalog_kind_number, 0, 0, 0, 7},
    {202, catalog_kind_dynamic_string, 1, 0, 0, 0}, {120, catalog_kind_dynamic_enum, 0, 12, 5, 1}, {186, catalog_kind_number, 0, 0, 0, 7},
    {136, catalog_kind_dynamic_string, 1, 0, 0, 0}, {153, catalog_kind_dynamic_number, 0, 0, 0, 1}, {159, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {213, catalog_kind_dynamic_number, 0, 0, 0, 3}, {218, catalog_kind_dynamic_number, 0, 0, 0, 4}, {202, catalog_kind_dynamic_string, 0, 0, 0, 5},
    {120, catalog_kind_dynamic_enum, 0, 12, 5, 6}, {186, catalog_kind_number, 0, 0, 0, 7}, {235, catalog_kind_any, 1, 0, 0, 0},
    {242, catalog_kind_dynamic_number, 0, 0, 0, 1}, {246, catalog_kind_dynamic_number, 0, 0, 0, 2}, {136, catalog_kind_dynamic_string, 1, 0, 0, 3},
    {120, catalog_kind_dynamic_enum, 0, 12, 5, 4}, {186, catalog_kind_number, 0, 0, 0, 7}, {261, catalog_kind_any, 1, 0, 0, 0},
    {266, catalog_kind_dynamic_string, 0, 0, 0, 1}, {136, catalog_kind_dynamic_string, 1, 0, 0, 2}, {179, catalog_kind_action, 0, 0, 0, 3},
    {276, catalog_kind_action, 0, 0, 0, 4}, {186, catalog_kind_number, 0, 0, 0, 7}, {298, catalog_kind_dynamic_boolean, 1, 0, 0, 0},
    {303, catalog_kind_dynamic_string, 0, 0, 0, 1}, {261, catalog_kind_any, 1, 0, 0, 2}, {309, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {321, catalog_kind_dynamic_string, 0, 0, 0, 4}, {136, catalog_kind_dynamic_string, 1, 0, 0, 5}, {179, catalog_kind_action, 0, 0, 0, 6},
    {331, catalog_kind_action, 0, 0, 0, 8}, {186, catalog_kind_number, 0, 0, 0, 7}, {351, catalog_kind_array, 7, 52, 2, 0},
    {261, catalog_kind_any, 1, 0, 0, 1}, {357, catalog_kind_dynamic_string, 1, 0, 0, 2}, {364, catalog_kind_dynamic_string_list, 0, 0, 0, 3},
    {136, catalog_kind_dynamic_string, 1, 0, 0, 4}, {179, catalog_kind_action, 0, 0, 0, 5}, {186, catalog_kind_number, 0, 0, 0, 7},
    {153, catalog_kind_string, 1, 0, 0, 255}, {125, catalog_kind_dynamic_string, 1, 0, 0, 255}};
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
    "quiet" "\000"
    "accent" "\000"
    "success" "\000"
    "warning" "\000"
    "error" "\000"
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
    "Palette" "\000"
    "lists" "\000"
    "change" "\000"
    "words" "\000"
    "MoveList" "\000"
    "";
const ProtocolCatalog protocol_catalog_work = {"io.github.simplesoftwareorg.jui.work.v1", "1.0", protocol_catalog_work_strings,
    protocol_catalog_work_names, protocol_catalog_work_types, protocol_catalog_work_properties, NULL, 7, 0, 6, NULL, 0xee75f6f05fd76932u, NULL, NULL,
    NULL, NULL, NULL, 0};

#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_form_names[] = {12, 19, 160, 166, 12, 176, 225, 236, 245};
static const CatalogType protocol_catalog_form_types[] = {{77, 1, 0, 8, 0, 0, 0, 0, 0, 1}, {84, 1, 8, 3, 0, 0, 0, 0, 1, 0},
    {104, 1, 11, 6, 0, 0, 0, 0, 1, 1}, {135, 1, 17, 7, 0, 0, 0, 0, 2, 0}, {189, 1, 24, 8, 0, 0, 0, 0, 2, 0}, {214, 1, 32, 8, 0, 0, 0, 0, 2, 0},
    {278, 1, 40, 5, 0, 0, 0, 0, 2, 1}, {309, 1, 45, 6, 0, 0, 0, 0, 3, 1}};
static const CatalogProperty protocol_catalog_form_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_string_list, 1, 0, 0, 1}, {28, catalog_kind_enum, 0, 0, 2, 2}, {33, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {45, catalog_kind_dynamic_boolean, 0, 0, 0, 4}, {50, catalog_kind_boolean, 0, 0, 0, 5}, {61, catalog_kind_child_list, 1, 0, 0, 255},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_string, 1, 0, 0, 1},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {33, catalog_kind_dynamic_string, 0, 0, 0, 2}, {97, catalog_kind_action, 0, 0, 0, 3}, {61, catalog_kind_child_list, 0, 0, 0, 255},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {117, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {123, catalog_kind_dynamic_string, 1, 0, 0, 2}, {127, catalog_kind_string, 0, 0, 0, 3}, {131, catalog_kind_string, 0, 0, 0, 4},
    {45, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {70, catalog_kind_number, 0, 0, 0, 7}, {6, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {151, catalog_kind_dynamic_string, 0, 0, 0, 1}, {160, catalog_kind_dynamic_string, 0, 0, 0, 2}, {171, catalog_kind_enum, 0, 2, 2, 3},
    {28, catalog_kind_enum, 0, 4, 2, 4}, {182, catalog_kind_dynamic_string_list, 0, 0, 0, 5}, {97, catalog_kind_action, 0, 0, 0, 6},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {198, catalog_kind_string, 1, 0, 0, 2}, {207, catalog_kind_string, 0, 0, 0, 3}, {127, catalog_kind_number, 0, 0, 0, 4},
    {131, catalog_kind_number, 0, 0, 0, 5}, {33, catalog_kind_dynamic_string, 0, 0, 0, 6}, {70, catalog_kind_number, 0, 0, 0, 7},
    {252, catalog_kind_enum, 0, 6, 3, 0}, {259, catalog_kind_number, 0, 0, 0, 1}, {270, catalog_kind_boolean, 0, 0, 0, 2},
    {61, catalog_kind_child_list, 1, 0, 0, 255}, {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {283, catalog_kind_boolean, 0, 0, 0, 1}, {292, catalog_kind_dynamic_string, 0, 0, 0, 2}, {297, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {303, catalog_kind_component_id, 1, 0, 0, 255}, {70, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_form_locations[] = {{61, catalog_kind_child_list, 6}, {61, catalog_kind_child_list, 4},
    {61, catalog_kind_child_list, 3}, {303, catalog_kind_component_id, 4}};
static const uint16_t protocol_catalog_form_size_hints[] = {0, 60, 0, 0, 0, 60, 0, 60, 252, 288, 0, 60, 0, 0, 0, 0};
static const char protocol_catalog_form_strings[] =
    "label" "\000"
    "value" "\000"
    "single" "\000"
    "multiple" "\000"
    "mode" "\000"
    "placeholder" "\000"
    "open" "\000"
    "searchable" "\000"
    "children" "\000"
    "weight" "\000"
    "Select" "\000"
    "SelectOption" "\000"
    "action" "\000"
    "AutoComplete" "\000"
    "start" "\000"
    "end" "\000"
    "min" "\000"
    "max" "\000"
    "DateRangePicker" "\000"
    "rangeEnd" "\000"
    "month" "\000"
    "week" "\000"
    "view" "\000"
    "range" "\000"
    "marked" "\000"
    "Calendar" "\000"
    "currency" "\000"
    "locale" "\000"
    "MoneyInput" "\000"
    "horizontal" "\000"
    "vertical" "\000"
    "inline" "\000"
    "layout" "\000"
    "labelWidth" "\000"
    "summary" "\000"
    "Form" "\000"
    "required" "\000"
    "help" "\000"
    "error" "\000"
    "child" "\000"
    "FormItem" "\000"
    "";
const ProtocolCatalog protocol_catalog_form = {"io.github.simplesoftwareorg.jui.form.v1", "1.0", protocol_catalog_form_strings,
    protocol_catalog_form_names, protocol_catalog_form_types, protocol_catalog_form_properties, NULL, 8, 0, 4, protocol_catalog_form_locations,
    0x4c08ea43e3323902u, NULL, protocol_catalog_form_size_hints};

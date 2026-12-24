#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_form_names[] = {12, 19, 135, 142, 150, 160, 169, 176, 185, 232, 238, 12, 248, 297, 308, 317};
static const CatalogType protocol_catalog_form_types[] = {{77, 1, 0, 8, 0, 0, 0, 0, 0, 1}, {84, 1, 8, 3, 0, 0, 0, 0, 1, 0},
    {104, 1, 11, 6, 0, 0, 0, 0, 1, 1}, {207, 1, 17, 8, 0, 0, 0, 0, 2, 0}, {261, 1, 25, 11, 0, 0, 0, 0, 2, 0}, {286, 1, 36, 8, 0, 0, 0, 0, 2, 0},
    {350, 1, 44, 5, 0, 0, 0, 0, 2, 1}, {381, 1, 49, 6, 0, 0, 0, 0, 3, 1}};
static const CatalogProperty protocol_catalog_form_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_string_list, 1, 0, 0, 1}, {28, catalog_kind_enum, 0, 0, 2, 2}, {33, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {45, catalog_kind_dynamic_boolean, 0, 0, 0, 4}, {50, catalog_kind_boolean, 0, 0, 0, 5}, {61, catalog_kind_child_list, 1, 0, 0, 255},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {33, catalog_kind_dynamic_string, 0, 0, 0, 2}, {97, catalog_kind_action, 0, 0, 0, 3}, {61, catalog_kind_child_list, 0, 0, 0, 255},
    {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {117, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {123, catalog_kind_dynamic_string, 1, 0, 0, 2}, {127, catalog_kind_string, 0, 0, 0, 3}, {131, catalog_kind_string, 0, 0, 0, 4},
    {45, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {192, catalog_kind_enum, 0, 2, 7, 6}, {70, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_string, 1, 0, 0, 0}, {223, catalog_kind_dynamic_string, 0, 0, 0, 1}, {232, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {243, catalog_kind_enum, 0, 9, 2, 3}, {28, catalog_kind_enum, 0, 11, 2, 4}, {254, catalog_kind_dynamic_string_list, 0, 0, 0, 5},
    {97, catalog_kind_action, 0, 0, 0, 6}, {127, catalog_kind_string, 0, 0, 0, 8}, {131, catalog_kind_string, 0, 0, 0, 9},
    {192, catalog_kind_enum, 0, 2, 7, 10}, {70, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_number, 1, 0, 0, 1}, {270, catalog_kind_string, 1, 0, 0, 2}, {279, catalog_kind_string, 0, 0, 0, 3},
    {127, catalog_kind_number, 0, 0, 0, 4}, {131, catalog_kind_number, 0, 0, 0, 5}, {33, catalog_kind_dynamic_string, 0, 0, 0, 6},
    {70, catalog_kind_number, 0, 0, 0, 7}, {324, catalog_kind_enum, 0, 13, 3, 0}, {331, catalog_kind_number, 0, 0, 0, 1},
    {342, catalog_kind_boolean, 0, 0, 0, 2}, {61, catalog_kind_child_list, 1, 0, 0, 255}, {70, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {355, catalog_kind_boolean, 0, 0, 0, 1}, {364, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {369, catalog_kind_dynamic_string, 0, 0, 0, 3}, {375, catalog_kind_component_id, 1, 0, 0, 255}, {70, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_number, 1, 0, 0, 0}, {270, catalog_kind_dynamic_string, 1, 0, 0, 1}, {390, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {399, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_form_functions[] = {{408, catalog_kind_string, 5, 55, 4}};
static const CatalogLocation protocol_catalog_form_locations[] = {{61, catalog_kind_child_list, 6}, {61, catalog_kind_child_list, 4},
    {61, catalog_kind_child_list, 3}, {375, catalog_kind_component_id, 4}};
static const uint16_t protocol_catalog_form_size_hints[] = {0, 60, 0, 0, 0, 60, 0, 60, 252, 288, 0, 60, 0, 0, 0, 0};
static const uint16_t protocol_catalog_form_type_metadata[] = {426, 0, 426, 426, 481, 426, 0, 0};
static const CatalogBound protocol_catalog_form_bounds[] = {{45, 1, 0.0, 0.0}};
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
    "monday" "\000"
    "tuesday" "\000"
    "wednesday" "\000"
    "thursday" "\000"
    "friday" "\000"
    "saturday" "\000"
    "sunday" "\000"
    "firstDayOfWeek" "\000"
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
    "decimals" "\000"
    "grouping" "\000"
    "formatMinorUnits" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":60}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":252,\"height\":288}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_form = {"io.github.simplesoftwareorg.jui.form.v1", "1.0", protocol_catalog_form_strings,
    protocol_catalog_form_names, protocol_catalog_form_types, protocol_catalog_form_properties, protocol_catalog_form_functions, 8, 1, 4,
    protocol_catalog_form_locations, 0xe40af3ca7fec0bc1u, NULL, protocol_catalog_form_size_hints, NULL, protocol_catalog_form_type_metadata,
    protocol_catalog_form_bounds, 1};

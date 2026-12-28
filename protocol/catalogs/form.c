#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_form_names[] = {119, 126, 134, 144, 153, 160, 169, 216, 222, 232, 239, 268, 274, 321, 332, 341};
static const CatalogType protocol_catalog_form_types[] = {{61, 1, 0, 8, 0, 0, 0, 0, 0, 1}, {68, 1, 8, 3, 0, 0, 0, 0, 1, 0},
    {88, 1, 11, 6, 0, 0, 0, 0, 1, 1}, {191, 1, 17, 8, 0, 0, 0, 0, 2, 0}, {285, 1, 25, 15, 0, 0, 0, 0, 2, 1}, {310, 1, 40, 8, 0, 0, 0, 0, 3, 0},
    {374, 1, 48, 5, 0, 0, 0, 0, 3, 1}, {405, 1, 53, 6, 0, 0, 0, 0, 4, 1}, {452, 1, 59, 9, 0, 0, 0, 0, 5, 0}, {480, 1, 68, 12, 0, 0, 0, 0, 5, 0}};
static const CatalogProperty protocol_catalog_form_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_string_list, 1, 0, 0, 1}, {12, catalog_kind_enum, 8, 103, 2, 2}, {17, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {29, catalog_kind_dynamic_boolean, 0, 0, 0, 4}, {34, catalog_kind_boolean, 0, 0, 0, 5}, {45, catalog_kind_child_list, 1, 0, 0, 255},
    {54, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {54, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {17, catalog_kind_dynamic_string, 0, 0, 0, 2}, {81, catalog_kind_action, 0, 0, 0, 3}, {45, catalog_kind_child_list, 0, 0, 0, 255},
    {54, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {101, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {107, catalog_kind_dynamic_string, 1, 0, 0, 2}, {111, catalog_kind_string, 0, 0, 0, 3}, {115, catalog_kind_string, 0, 0, 0, 4},
    {29, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {176, catalog_kind_enum, 0, 0, 7, 6}, {54, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_string, 1, 0, 0, 0}, {207, catalog_kind_dynamic_string, 0, 0, 0, 1}, {216, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {227, catalog_kind_enum, 0, 7, 2, 3}, {12, catalog_kind_enum, 0, 9, 2, 4}, {245, catalog_kind_dynamic_string_list, 0, 0, 0, 5},
    {81, catalog_kind_action, 0, 0, 0, 6}, {111, catalog_kind_dynamic_string, 0, 0, 0, 8}, {115, catalog_kind_dynamic_string, 0, 0, 0, 9},
    {176, catalog_kind_enum, 0, 0, 7, 10}, {252, catalog_kind_dynamic_string, 0, 0, 0, 11}, {258, catalog_kind_dynamic_string, 0, 0, 0, 12},
    {280, catalog_kind_enum, 0, 11, 2, 13}, {45, catalog_kind_child_list, 0, 0, 0, 255}, {54, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_number, 1, 0, 0, 1}, {294, catalog_kind_string, 1, 0, 0, 2},
    {303, catalog_kind_string, 0, 0, 0, 3}, {111, catalog_kind_number, 0, 0, 0, 4}, {115, catalog_kind_number, 0, 0, 0, 5},
    {17, catalog_kind_dynamic_string, 0, 0, 0, 6}, {54, catalog_kind_number, 0, 0, 0, 7}, {348, catalog_kind_enum, 0, 13, 3, 0},
    {355, catalog_kind_number, 0, 0, 0, 1}, {366, catalog_kind_boolean, 0, 0, 0, 2}, {45, catalog_kind_child_list, 1, 0, 0, 255},
    {54, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {379, catalog_kind_boolean, 0, 0, 0, 1},
    {388, catalog_kind_dynamic_string, 0, 0, 0, 2}, {393, catalog_kind_dynamic_string, 0, 0, 0, 3}, {399, catalog_kind_component_id, 1, 0, 0, 255},
    {54, catalog_kind_number, 0, 0, 0, 7}, {414, catalog_kind_dynamic_string, 1, 0, 0, 0}, {418, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {423, catalog_kind_dynamic_string, 0, 0, 0, 2}, {428, catalog_kind_dynamic_string, 0, 0, 0, 3}, {434, catalog_kind_enum, 8, 20, 59, 4},
    {439, catalog_kind_dynamic_enum, 8, 2, 5, 5}, {447, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {81, catalog_kind_action, 0, 0, 0, 8},
    {54, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {423, catalog_kind_boolean, 0, 0, 0, 2}, {111, catalog_kind_dynamic_string, 0, 0, 0, 3}, {115, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {466, catalog_kind_number, 0, 0, 0, 5}, {252, catalog_kind_dynamic_string, 0, 0, 0, 6}, {17, catalog_kind_dynamic_string, 0, 0, 0, 8},
    {29, catalog_kind_dynamic_boolean, 0, 0, 0, 9}, {471, catalog_kind_boolean, 0, 0, 0, 10}, {81, catalog_kind_action, 0, 0, 0, 11},
    {54, catalog_kind_number, 0, 0, 0, 7}, {6, catalog_kind_dynamic_number, 1, 0, 0, 0}, {294, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {490, catalog_kind_dynamic_number, 0, 0, 0, 2}, {499, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_form_functions[] = {{508, catalog_kind_string, 5, 80, 4}};
static const CatalogLocation protocol_catalog_form_locations[] = {{45, catalog_kind_child_list, 6}, {45, catalog_kind_child_list, 4},
    {45, catalog_kind_child_list, 13}, {45, catalog_kind_child_list, 3}, {399, catalog_kind_component_id, 4}};
static const uint16_t protocol_catalog_form_size_hints[] = {0, 60, 0, 0, 0, 60, 0, 60, 252, 288, 0, 60, 0, 0, 0, 0, 0, 0, 0, 60};
static const uint16_t protocol_catalog_form_type_metadata[] = {526, 0, 526, 526, 581, 526, 0, 0, 0, 526};
static const CatalogBound protocol_catalog_form_bounds[] = {{49, 1, 0.0, 0.0}, {73, 3, 5.0, 60.0}};
static const char protocol_catalog_form_strings[] =
    "label" "\000"
    "value" "\000"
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
    "single" "\000"
    "range" "\000"
    "marked" "\000"
    "today" "\000"
    "emptyText" "\000"
    "signs" "\000"
    "boxes" "\000"
    "days" "\000"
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
    "day" "\000"
    "text" "\000"
    "time" "\000"
    "state" "\000"
    "icon" "\000"
    "juiTone" "\000"
    "main" "\000"
    "CalendarEntry" "\000"
    "step" "\000"
    "disabled" "\000"
    "WhenInput" "\000"
    "decimals" "\000"
    "grouping" "\000"
    "formatMinorUnits" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":60}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":252,\"height\":288}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_form = {"io.github.simplesoftwareorg.jui.form.v1", "1.0", protocol_catalog_form_strings,
    protocol_catalog_form_names, protocol_catalog_form_types, protocol_catalog_form_properties, protocol_catalog_form_functions, 10, 1, 4,
    protocol_catalog_form_locations, 0x88b821a5464e12b6u, NULL, protocol_catalog_form_size_hints, NULL, protocol_catalog_form_type_metadata,
    protocol_catalog_form_bounds, 2};

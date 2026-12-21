#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 54, 62, 68, 73, 78, 92, 97, 104, 117, 131, 144, 157, 171, 175, 185, 198, 209, 223,
    228, 235, 241, 247, 254, 263, 268, 274, 280, 292, 301, 313, 320, 325, 330, 335, 346, 351, 360, 365, 370, 379, 389, 406, 420, 426, 434, 441, 447,
    453, 458, 464, 472, 479, 486, 491, 500, 506, 519, 528, 541, 546, 555, 563, 568, 575, 586, 600, 611, 622, 632, 641, 696, 703, 707, 719, 732, 744,
    750, 744, 696, 703, 750, 744, 696, 703, 719, 707, 732, 750, 696, 703, 744, 750, 783, 792, 826, 833, 792, 783, 939, 947, 955, 1024, 1033, 1040,
    1050, 1106, 1124, 1150, 1159};
static const CatalogType protocol_catalog_basic_types[] = {{33, 1, 0, 3, 0, 0, 0, 0, 0, 0}, {151, 1, 3, 5, 0, 0, 0, 0, 0, 0},
    {654, 1, 8, 2, 0, 0, 0, 0, 0, 0}, {669, 1, 10, 3, 0, 0, 0, 0, 0, 0}, {675, 1, 13, 3, 0, 0, 0, 0, 0, 0}, {772, 1, 16, 4, 0, 0, 0, 0, 0, 1},
    {776, 1, 20, 4, 0, 0, 0, 0, 1, 1}, {859, 1, 24, 6, 0, 0, 0, 0, 2, 1}, {870, 1, 30, 2, 0, 0, 0, 0, 3, 1}, {899, 1, 32, 2, 0, 0, 0, 0, 4, 1},
    {920, 1, 36, 3, 0, 0, 0, 0, 5, 2}, {931, 1, 39, 2, 0, 0, 0, 0, 7, 0}, {993, 5, 41, 6, 0, 0, 0, 0, 7, 1}, {1087, 5, 47, 8, 0, 0, 0, 0, 8, 0},
    {1097, 5, 55, 4, 0, 0, 0, 0, 8, 0}, {1189, 5, 59, 8, 0, 0, 0, 0, 8, 0}, {1216, 5, 69, 7, 0, 0, 0, 0, 8, 0}, {1245, 5, 76, 8, 0, 0, 0, 0, 8, 0}};
static const CatalogProperty protocol_catalog_basic_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 0, 2, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {38, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {42, catalog_kind_dynamic_string, 0, 0, 0, 1}, {88, catalog_kind_enum, 0, 2, 5, 2}, {18, catalog_kind_enum, 0, 7, 6, 3},
    {26, catalog_kind_number, 0, 0, 0, 4}, {649, catalog_kind_dynamic_enum, 1, 13, 59, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {38, catalog_kind_dynamic_string, 1, 0, 0, 0}, {659, catalog_kind_dynamic_string, 0, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {38, catalog_kind_dynamic_string, 1, 0, 0, 0}, {42, catalog_kind_dynamic_string, 0, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {687, catalog_kind_child_list, 1, 0, 0, 0}, {758, catalog_kind_enum, 0, 72, 7, 1}, {766, catalog_kind_enum, 0, 79, 4, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {687, catalog_kind_child_list, 1, 0, 0, 0}, {758, catalog_kind_enum, 0, 83, 7, 1},
    {766, catalog_kind_enum, 0, 90, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {687, catalog_kind_child_list, 1, 0, 0, 0},
    {803, catalog_kind_enum, 0, 94, 2, 1}, {766, catalog_kind_enum, 0, 79, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {813, catalog_kind_binding, 0, 0, 0, 4}, {842, catalog_kind_enum, 0, 96, 2, 5}, {864, catalog_kind_component_id, 1, 0, 0, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {875, catalog_kind_array, 7, 34, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {880, catalog_kind_dynamic_string, 1, 0, 0, 255}, {864, catalog_kind_component_id, 1, 0, 0, 255}, {904, catalog_kind_component_id, 1, 0, 0, 0},
    {912, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {926, catalog_kind_enum, 0, 98, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {864, catalog_kind_component_id, 1, 0, 0, 0}, {18, catalog_kind_enum, 0, 100, 3, 1},
    {966, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {973, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {985, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1000, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1006, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1012, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 103, 4, 3},
    {26, catalog_kind_number, 0, 0, 0, 4}, {1059, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1068, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1078, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1000, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1006, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1078, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1000, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 107, 2, 1}, {1142, catalog_kind_array, 7, 67, 2, 2},
    {1006, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1165, catalog_kind_enum, 0, 109, 2, 4}, {1178, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1078, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1000, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1006, catalog_kind_string, 1, 0, 0, 255}, {1000, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1202, catalog_kind_number, 0, 0, 0, 1},
    {1206, catalog_kind_number, 1, 0, 0, 2}, {1006, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1210, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1078, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1006, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1223, catalog_kind_boolean, 0, 0, 0, 1}, {1234, catalog_kind_boolean, 0, 0, 0, 2}, {1202, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1206, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1000, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1078, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1006, catalog_kind_any, 1, 0, 0, 0}, {1006, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1268, catalog_kind_string, 1, 0, 0, 1}, {1006, catalog_kind_any, 1, 0, 0, 0}, {1202, catalog_kind_number, 0, 0, 0, 1},
    {1206, catalog_kind_number, 0, 0, 0, 2}, {1006, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1202, catalog_kind_number, 0, 0, 0, 1},
    {1206, catalog_kind_number, 0, 0, 0, 2}, {1006, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1006, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1006, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1316, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1325, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1006, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1347, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1316, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1325, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1006, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1371, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1006, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1389, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1394, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1398, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1402, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1406, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1411, catalog_kind_dynamic_string, 1, 0, 0, 6}, {38, catalog_kind_any, 1, 0, 0, 0},
    {1435, catalog_kind_array, 1, 0, 0, 0}, {1435, catalog_kind_array, 1, 0, 0, 0}, {1006, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1259, catalog_kind_validation, 5, 84, 1},
    {1276, catalog_kind_validation, 5, 85, 2}, {1282, catalog_kind_validation, 5, 87, 3}, {1289, catalog_kind_validation, 5, 90, 3},
    {1297, catalog_kind_validation, 5, 93, 1}, {1303, catalog_kind_string, 5, 94, 1}, {1334, catalog_kind_string, 5, 95, 3},
    {1356, catalog_kind_string, 5, 98, 4}, {1378, catalog_kind_string, 5, 102, 2}, {1417, catalog_kind_string, 5, 104, 7},
    {1427, catalog_kind_void, 13, 111, 1}, {1442, catalog_kind_boolean, 5, 112, 1}, {1446, catalog_kind_boolean, 5, 113, 1},
    {1449, catalog_kind_boolean, 5, 114, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{687, catalog_kind_child_list, 0}, {687, catalog_kind_child_list, 0},
    {687, catalog_kind_child_list, 0}, {864, catalog_kind_component_id, 0}, {886, catalog_kind_component_id, 0}, {904, catalog_kind_component_id, 0},
    {912, catalog_kind_component_id, 1}, {864, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{73, 1, 1.0, 0.0}};
static const char protocol_catalog_basic_strings[] =
    "text" "\000"
    "caption" "\000"
    "body" "\000"
    "variant" "\000"
    "weight" "\000"
    "Text" "\000"
    "url" "\000"
    "description" "\000"
    "contain" "\000"
    "cover" "\000"
    "fill" "\000"
    "none" "\000"
    "scaleDown" "\000"
    "fit" "\000"
    "icon" "\000"
    "avatar" "\000"
    "smallFeature" "\000"
    "mediumFeature" "\000"
    "largeFeature" "\000"
    "header" "\000"
    "Image" "\000"
    "accountCircle" "\000"
    "add" "\000"
    "arrowBack" "\000"
    "arrowForward" "\000"
    "attachFile" "\000"
    "calendarToday" "\000"
    "call" "\000"
    "camera" "\000"
    "check" "\000"
    "close" "\000"
    "delete" "\000"
    "download" "\000"
    "edit" "\000"
    "event" "\000"
    "error" "\000"
    "fastForward" "\000"
    "favorite" "\000"
    "favoriteOff" "\000"
    "folder" "\000"
    "help" "\000"
    "home" "\000"
    "info" "\000"
    "locationOn" "\000"
    "lock" "\000"
    "lockOpen" "\000"
    "mail" "\000"
    "menu" "\000"
    "moreVert" "\000"
    "moreHoriz" "\000"
    "notificationsOff" "\000"
    "notifications" "\000"
    "pause" "\000"
    "payment" "\000"
    "person" "\000"
    "phone" "\000"
    "photo" "\000"
    "play" "\000"
    "print" "\000"
    "refresh" "\000"
    "rewind" "\000"
    "search" "\000"
    "send" "\000"
    "settings" "\000"
    "share" "\000"
    "shoppingCart" "\000"
    "skipNext" "\000"
    "skipPrevious" "\000"
    "star" "\000"
    "starHalf" "\000"
    "starOff" "\000"
    "stop" "\000"
    "upload" "\000"
    "visibility" "\000"
    "visibilityOff" "\000"
    "volumeDown" "\000"
    "volumeMute" "\000"
    "volumeOff" "\000"
    "volumeUp" "\000"
    "warning" "\000"
    "name" "\000"
    "Icon" "\000"
    "posterUrl" "\000"
    "Video" "\000"
    "AudioPlayer" "\000"
    "children" "\000"
    "center" "\000"
    "end" "\000"
    "spaceAround" "\000"
    "spaceBetween" "\000"
    "spaceEvenly" "\000"
    "start" "\000"
    "stretch" "\000"
    "justify" "\000"
    "align" "\000"
    "Row" "\000"
    "Column" "\000"
    "vertical" "\000"
    "horizontal" "\000"
    "direction" "\000"
    "juiSelection" "\000"
    "single" "\000"
    "multiple" "\000"
    "juiSelectionMode" "\000"
    "List" "\000"
    "child" "\000"
    "Card" "\000"
    "tabs" "\000"
    "title" "\000"
    "tabs/*/child" "\000"
    "Tabs" "\000"
    "trigger" "\000"
    "content" "\000"
    "Modal" "\000"
    "axis" "\000"
    "Divider" "\000"
    "default" "\000"
    "primary" "\000"
    "borderless" "\000"
    "action" "\000"
    "juiShortcut" "\000"
    "juiBusy" "\000"
    "Button" "\000"
    "label" "\000"
    "value" "\000"
    "placeholder" "\000"
    "longText" "\000"
    "number" "\000"
    "shortText" "\000"
    "obscured" "\000"
    "readOnly" "\000"
    "maxLength" "\000"
    "disabled" "\000"
    "TextField" "\000"
    "CheckBox" "\000"
    "multipleSelection" "\000"
    "mutuallyExclusive" "\000"
    "options" "\000"
    "checkbox" "\000"
    "chips" "\000"
    "displayStyle" "\000"
    "filterable" "\000"
    "ChoicePicker" "\000"
    "min" "\000"
    "max" "\000"
    "steps" "\000"
    "Slider" "\000"
    "enableDate" "\000"
    "enableTime" "\000"
    "DateTimeInput" "\000"
    "required" "\000"
    "pattern" "\000"
    "regex" "\000"
    "length" "\000"
    "numeric" "\000"
    "email" "\000"
    "formatString" "\000"
    "decimals" "\000"
    "grouping" "\000"
    "formatNumber" "\000"
    "currency" "\000"
    "formatCurrency" "\000"
    "format" "\000"
    "formatDate" "\000"
    "zero" "\000"
    "one" "\000"
    "two" "\000"
    "few" "\000"
    "many" "\000"
    "other" "\000"
    "pluralize" "\000"
    "openUrl" "\000"
    "values" "\000"
    "and" "\000"
    "or" "\000"
    "not" "\000"
    "";
const char protocol_catalog_basic_extensions[] =
    "{\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],\"Button\":[\"juiShortcut\",\"juiBusy\"],\"List\":[\"juiSele"
    "ction\",\"juiSelectionMode\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"]"
    ",\"DateTimeInput\":[\"disabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

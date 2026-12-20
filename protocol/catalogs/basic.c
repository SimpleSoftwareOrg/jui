#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 54, 62, 68, 73, 78, 92, 97, 104, 117, 131, 144, 157, 171, 175, 185, 198, 209, 223,
    228, 235, 241, 247, 254, 263, 268, 274, 280, 292, 301, 313, 320, 325, 330, 335, 346, 351, 360, 365, 370, 379, 389, 406, 420, 426, 434, 441, 447,
    453, 458, 464, 472, 479, 486, 491, 500, 506, 519, 528, 541, 546, 555, 563, 568, 575, 586, 600, 611, 622, 632, 641, 696, 703, 707, 719, 732, 744,
    750, 744, 696, 703, 750, 744, 696, 703, 719, 707, 732, 750, 696, 703, 744, 750, 783, 792, 826, 833, 792, 783, 933, 941, 949, 1010, 1019, 1026,
    1036, 1092, 1110, 1136, 1145};
static const CatalogType protocol_catalog_basic_types[] = {{33, 1, 0, 3, 0, 0, 0, 0, 0, 0}, {151, 1, 3, 5, 0, 0, 0, 0, 0, 0},
    {654, 1, 8, 2, 0, 0, 0, 0, 0, 0}, {669, 1, 10, 3, 0, 0, 0, 0, 0, 0}, {675, 1, 13, 3, 0, 0, 0, 0, 0, 0}, {772, 1, 16, 4, 0, 0, 0, 0, 0, 1},
    {776, 1, 20, 4, 0, 0, 0, 0, 1, 1}, {859, 1, 24, 6, 0, 0, 0, 0, 2, 1}, {870, 1, 30, 2, 0, 0, 0, 0, 3, 1}, {893, 1, 32, 2, 0, 0, 0, 0, 4, 1},
    {914, 1, 34, 3, 0, 0, 0, 0, 5, 2}, {925, 1, 37, 2, 0, 0, 0, 0, 7, 0}, {979, 5, 39, 5, 0, 0, 0, 0, 7, 1}, {1073, 5, 44, 8, 0, 0, 0, 0, 8, 0},
    {1083, 5, 52, 4, 0, 0, 0, 0, 8, 0}, {1175, 5, 56, 8, 0, 0, 0, 0, 8, 0}, {1202, 5, 64, 7, 0, 0, 0, 0, 8, 0}, {1231, 5, 71, 8, 0, 0, 0, 0, 8, 0}};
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
    {26, catalog_kind_number, 0, 0, 0, 1}, {875, catalog_kind_array, 1, 0, 0, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {898, catalog_kind_component_id, 1, 0, 0, 0}, {906, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {920, catalog_kind_enum, 0, 98, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {864, catalog_kind_component_id, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 100, 3, 1}, {960, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {967, catalog_kind_dynamic_string, 0, 0, 0, 4}, {986, catalog_kind_dynamic_string, 1, 0, 0, 0}, {992, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {998, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 103, 4, 3}, {26, catalog_kind_number, 0, 0, 0, 4},
    {1045, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1054, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1064, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {986, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {992, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1064, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {986, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 107, 2, 1}, {1128, catalog_kind_array, 1, 0, 0, 2},
    {992, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1151, catalog_kind_enum, 0, 109, 2, 4}, {1164, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1064, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {986, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {1188, catalog_kind_number, 0, 0, 0, 1}, {1192, catalog_kind_number, 1, 0, 0, 2}, {992, catalog_kind_dynamic_number, 1, 0, 0, 3},
    {1196, catalog_kind_number, 0, 0, 0, 4}, {26, catalog_kind_number, 0, 0, 0, 5}, {1064, catalog_kind_dynamic_boolean, 0, 0, 0, 6},
    {992, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1209, catalog_kind_boolean, 0, 0, 0, 1}, {1220, catalog_kind_boolean, 0, 0, 0, 2},
    {1188, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1192, catalog_kind_dynamic_string, 0, 0, 0, 4}, {986, catalog_kind_dynamic_string, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1064, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {992, catalog_kind_any, 1, 0, 0, 0},
    {992, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1254, catalog_kind_string, 1, 0, 0, 1}, {992, catalog_kind_any, 1, 0, 0, 0},
    {1188, catalog_kind_number, 0, 0, 0, 1}, {1192, catalog_kind_number, 0, 0, 0, 2}, {992, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1188, catalog_kind_number, 0, 0, 0, 1}, {1192, catalog_kind_number, 0, 0, 0, 2}, {992, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {992, catalog_kind_dynamic_string, 1, 0, 0, 0}, {992, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1302, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1311, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {992, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1333, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1302, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1311, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {992, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1357, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {992, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1375, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1380, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1384, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1388, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1392, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1397, catalog_kind_dynamic_string, 1, 0, 0, 6}, {38, catalog_kind_any, 1, 0, 0, 0},
    {1421, catalog_kind_array, 1, 0, 0, 0}, {1421, catalog_kind_array, 1, 0, 0, 0}, {992, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1245, catalog_kind_validation, 5, 79, 1},
    {1262, catalog_kind_validation, 5, 80, 2}, {1268, catalog_kind_validation, 5, 82, 3}, {1275, catalog_kind_validation, 5, 85, 3},
    {1283, catalog_kind_validation, 5, 88, 1}, {1289, catalog_kind_string, 5, 89, 1}, {1320, catalog_kind_string, 5, 90, 3},
    {1342, catalog_kind_string, 5, 93, 4}, {1364, catalog_kind_string, 5, 97, 2}, {1403, catalog_kind_string, 5, 99, 7},
    {1413, catalog_kind_void, 13, 106, 1}, {1428, catalog_kind_boolean, 5, 107, 1}, {1432, catalog_kind_boolean, 5, 108, 1},
    {1435, catalog_kind_boolean, 5, 109, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{687, catalog_kind_child_list, 0}, {687, catalog_kind_child_list, 0},
    {687, catalog_kind_child_list, 0}, {864, catalog_kind_component_id, 0}, {880, catalog_kind_component_id, 0}, {898, catalog_kind_component_id, 0},
    {906, catalog_kind_component_id, 1}, {864, catalog_kind_component_id, 0}};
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
    "{\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],\"Button\":[\"juiShortcut\"],\"List\":[\"juiSelection\",\"ju"
    "iSelectionMode\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],\"DateTime"
    "Input\":[\"disabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL};

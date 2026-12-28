#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 45, 51, 58, 66, 74, 98, 104, 140, 148, 154, 159, 164, 178, 183, 190, 203, 217, 230,
    243, 257, 261, 271, 284, 295, 309, 314, 321, 327, 333, 340, 349, 354, 74, 360, 372, 381, 393, 400, 405, 410, 415, 426, 431, 440, 445, 450, 459,
    469, 486, 500, 506, 514, 521, 527, 533, 538, 544, 552, 559, 566, 571, 580, 586, 599, 608, 621, 626, 635, 643, 648, 655, 666, 680, 691, 702, 712,
    66, 768, 775, 779, 791, 804, 816, 822, 816, 768, 775, 822, 816, 768, 775, 791, 779, 804, 822, 768, 775, 816, 822, 875, 884, 918, 925, 66, 884,
    875, 1025, 1033, 1041, 74, 1125, 1134, 1141, 1151, 1207, 1225, 1251, 1260};
static const CatalogType protocol_catalog_basic_types[] = {{119, 1, 0, 7, 0, 0, 0, 0, 0, 0}, {237, 1, 7, 5, 0, 0, 0, 0, 0, 0},
    {726, 1, 12, 3, 0, 0, 0, 0, 0, 0}, {741, 1, 15, 3, 0, 0, 0, 0, 0, 0}, {747, 1, 18, 3, 0, 0, 0, 0, 0, 0}, {844, 1, 21, 4, 0, 0, 0, 0, 0, 1},
    {868, 1, 25, 6, 0, 0, 0, 0, 1, 1}, {951, 1, 31, 8, 0, 0, 0, 0, 2, 1}, {962, 1, 39, 3, 0, 0, 0, 0, 3, 1}, {985, 1, 42, 2, 0, 0, 0, 0, 4, 1},
    {1006, 1, 46, 3, 0, 0, 0, 0, 5, 2}, {1017, 1, 49, 2, 0, 0, 0, 0, 7, 0}, {1094, 5, 51, 8, 0, 0, 0, 0, 7, 1}, {1188, 5, 59, 8, 0, 0, 0, 0, 8, 0},
    {1198, 5, 67, 4, 0, 0, 0, 0, 8, 0}, {1290, 5, 71, 8, 0, 0, 0, 0, 8, 0}, {1317, 5, 81, 7, 0, 0, 0, 0, 8, 0}, {1346, 5, 88, 8, 0, 0, 0, 0, 8, 0}};
static const CatalogProperty protocol_catalog_basic_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 0, 2, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {33, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {80, catalog_kind_dynamic_enum, 0, 2, 5, 4}, {88, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {111, catalog_kind_dynamic_enum, 0, 7, 2, 6},
    {124, catalog_kind_dynamic_string, 1, 0, 0, 0}, {128, catalog_kind_dynamic_string, 0, 0, 0, 1}, {174, catalog_kind_enum, 0, 9, 5, 2},
    {18, catalog_kind_enum, 0, 14, 6, 3}, {26, catalog_kind_number, 0, 0, 0, 4}, {721, catalog_kind_dynamic_enum, 1, 20, 59, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {80, catalog_kind_dynamic_enum, 0, 2, 5, 2}, {124, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {731, catalog_kind_dynamic_string, 0, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {124, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {128, catalog_kind_dynamic_string, 0, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {759, catalog_kind_child_list, 1, 0, 0, 0},
    {830, catalog_kind_enum, 0, 79, 7, 1}, {838, catalog_kind_enum, 0, 86, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {759, catalog_kind_child_list, 1, 0, 0, 0}, {830, catalog_kind_enum, 0, 90, 7, 1}, {838, catalog_kind_enum, 0, 97, 4, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {848, catalog_kind_boolean, 0, 0, 0, 4}, {856, catalog_kind_boolean, 0, 0, 0, 5},
    {759, catalog_kind_child_list, 1, 0, 0, 0}, {895, catalog_kind_enum, 0, 101, 2, 1}, {838, catalog_kind_enum, 0, 86, 4, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {905, catalog_kind_binding, 0, 0, 0, 4}, {934, catalog_kind_enum, 0, 103, 2, 5},
    {848, catalog_kind_boolean, 0, 0, 0, 6}, {856, catalog_kind_boolean, 0, 0, 0, 7}, {956, catalog_kind_component_id, 1, 0, 0, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {80, catalog_kind_dynamic_enum, 0, 105, 1, 2}, {967, catalog_kind_array, 7, 44, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {98, catalog_kind_dynamic_string, 1, 0, 0, 255}, {956, catalog_kind_component_id, 1, 0, 0, 255},
    {990, catalog_kind_component_id, 1, 0, 0, 0}, {998, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {1012, catalog_kind_enum, 0, 106, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {956, catalog_kind_component_id, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 108, 3, 1}, {1052, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {1059, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1071, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1079, catalog_kind_boolean, 0, 0, 0, 6},
    {80, catalog_kind_dynamic_enum, 0, 111, 1, 7}, {1101, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1107, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {1113, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 112, 4, 3}, {26, catalog_kind_number, 0, 0, 0, 4},
    {1160, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1169, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1179, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1101, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1107, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1179, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1101, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 116, 2, 1}, {1243, catalog_kind_array, 7, 79, 2, 2},
    {1107, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1266, catalog_kind_enum, 0, 118, 2, 4}, {1279, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1179, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1101, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1107, catalog_kind_string, 1, 0, 0, 255}, {1101, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1303, catalog_kind_number, 0, 0, 0, 1},
    {1307, catalog_kind_number, 1, 0, 0, 2}, {1107, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1311, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1179, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1107, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1324, catalog_kind_boolean, 0, 0, 0, 1}, {1335, catalog_kind_boolean, 0, 0, 0, 2}, {1303, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1307, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1101, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1179, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1107, catalog_kind_any, 1, 0, 0, 0}, {1107, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1369, catalog_kind_string, 1, 0, 0, 1}, {1107, catalog_kind_any, 1, 0, 0, 0}, {1303, catalog_kind_number, 0, 0, 0, 1},
    {1307, catalog_kind_number, 0, 0, 0, 2}, {1107, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1303, catalog_kind_number, 0, 0, 0, 1},
    {1307, catalog_kind_number, 0, 0, 0, 2}, {1107, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1107, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1107, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1417, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1426, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1107, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1448, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1417, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1426, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1107, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1472, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1107, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1490, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1495, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1499, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1503, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1507, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1512, catalog_kind_dynamic_string, 1, 0, 0, 6}, {124, catalog_kind_any, 1, 0, 0, 0},
    {1536, catalog_kind_array, 1, 0, 0, 0}, {1536, catalog_kind_array, 1, 0, 0, 0}, {1107, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1360, catalog_kind_validation, 5, 96, 1},
    {1377, catalog_kind_validation, 5, 97, 2}, {1383, catalog_kind_validation, 5, 99, 3}, {1390, catalog_kind_validation, 5, 102, 3},
    {1398, catalog_kind_validation, 5, 105, 1}, {1404, catalog_kind_string, 5, 106, 1}, {1435, catalog_kind_string, 5, 107, 3},
    {1457, catalog_kind_string, 5, 110, 4}, {1479, catalog_kind_string, 5, 114, 2}, {1518, catalog_kind_string, 5, 116, 7},
    {1528, catalog_kind_void, 13, 123, 1}, {1543, catalog_kind_boolean, 5, 124, 1}, {1547, catalog_kind_boolean, 5, 125, 1},
    {1550, catalog_kind_boolean, 5, 126, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{759, catalog_kind_child_list, 0}, {759, catalog_kind_child_list, 0},
    {759, catalog_kind_child_list, 0}, {956, catalog_kind_component_id, 0}, {972, catalog_kind_component_id, 0}, {990, catalog_kind_component_id, 0},
    {998, catalog_kind_component_id, 1}, {956, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{85, 1, 1.0, 0.0}};
static const char protocol_catalog_basic_strings[] =
    "text" "\000"
    "caption" "\000"
    "body" "\000"
    "variant" "\000"
    "weight" "\000"
    "juiVerbatim" "\000"
    "quiet" "\000"
    "accent" "\000"
    "success" "\000"
    "warning" "\000"
    "error" "\000"
    "juiTone" "\000"
    "juiStrong" "\000"
    "title" "\000"
    "figure" "\000"
    "juiSize" "\000"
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
    "juiRows" "\000"
    "juiRowLines" "\000"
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
    "juiBusy" "\000"
    "juiBusyOnPress" "\000"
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
    "{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\",\"juiSize\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disable"
    "d\"],\"Button\":[\"juiShortcut\",\"juiBusy\",\"juiBusyOnPress\",\"juiTone\"],\"Icon\":[\"juiTone\"],\"Card\":[\"juiTon"
    "e\"],\"Column\":[\"juiRows\",\"juiRowLines\"],\"List\":[\"juiSelection\",\"juiSelectionMode\",\"juiRows\",\"juiRowLi"
    "nes\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],\"DateTimeInput\":[\"di"
    "sabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

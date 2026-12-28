#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 45, 51, 58, 66, 74, 119, 127, 133, 138, 143, 157, 162, 169, 182, 196, 209, 222, 236,
    240, 250, 263, 274, 288, 293, 300, 306, 312, 319, 328, 333, 74, 339, 351, 360, 372, 379, 384, 389, 394, 405, 410, 419, 424, 429, 438, 448, 465,
    479, 485, 493, 500, 506, 512, 517, 523, 531, 538, 545, 550, 559, 565, 578, 587, 600, 605, 614, 622, 627, 634, 645, 659, 670, 681, 691, 66, 747,
    754, 758, 770, 783, 795, 801, 795, 747, 754, 801, 795, 747, 754, 770, 758, 783, 801, 747, 754, 795, 801, 854, 863, 897, 904, 66, 863, 854, 1010,
    1018, 1026, 74, 1110, 1119, 1126, 1136, 1192, 1210, 1236, 1245};
static const CatalogType protocol_catalog_basic_types[] = {{98, 1, 0, 6, 0, 0, 0, 0, 0, 0}, {216, 1, 6, 5, 0, 0, 0, 0, 0, 0},
    {705, 1, 11, 3, 0, 0, 0, 0, 0, 0}, {720, 1, 14, 3, 0, 0, 0, 0, 0, 0}, {726, 1, 17, 3, 0, 0, 0, 0, 0, 0}, {823, 1, 20, 4, 0, 0, 0, 0, 0, 1},
    {847, 1, 24, 6, 0, 0, 0, 0, 1, 1}, {930, 1, 30, 8, 0, 0, 0, 0, 2, 1}, {941, 1, 38, 3, 0, 0, 0, 0, 3, 1}, {970, 1, 41, 2, 0, 0, 0, 0, 4, 1},
    {991, 1, 45, 3, 0, 0, 0, 0, 5, 2}, {1002, 1, 48, 2, 0, 0, 0, 0, 7, 0}, {1079, 5, 50, 8, 0, 0, 0, 0, 7, 1}, {1173, 5, 58, 8, 0, 0, 0, 0, 8, 0},
    {1183, 5, 66, 4, 0, 0, 0, 0, 8, 0}, {1275, 5, 70, 8, 0, 0, 0, 0, 8, 0}, {1302, 5, 80, 7, 0, 0, 0, 0, 8, 0}, {1331, 5, 87, 8, 0, 0, 0, 0, 8, 0}};
static const CatalogProperty protocol_catalog_basic_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 0, 2, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {33, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {80, catalog_kind_dynamic_enum, 0, 2, 5, 4}, {88, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {103, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {107, catalog_kind_dynamic_string, 0, 0, 0, 1}, {153, catalog_kind_enum, 0, 7, 5, 2}, {18, catalog_kind_enum, 0, 12, 6, 3},
    {26, catalog_kind_number, 0, 0, 0, 4}, {700, catalog_kind_dynamic_enum, 1, 18, 59, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {80, catalog_kind_dynamic_enum, 0, 2, 5, 2}, {103, catalog_kind_dynamic_string, 1, 0, 0, 0}, {710, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {26, catalog_kind_number, 0, 0, 0, 2}, {103, catalog_kind_dynamic_string, 1, 0, 0, 0}, {107, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {26, catalog_kind_number, 0, 0, 0, 2}, {738, catalog_kind_child_list, 1, 0, 0, 0}, {809, catalog_kind_enum, 0, 77, 7, 1},
    {817, catalog_kind_enum, 0, 84, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {738, catalog_kind_child_list, 1, 0, 0, 0},
    {809, catalog_kind_enum, 0, 88, 7, 1}, {817, catalog_kind_enum, 0, 95, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {827, catalog_kind_boolean, 0, 0, 0, 4}, {835, catalog_kind_boolean, 0, 0, 0, 5}, {738, catalog_kind_child_list, 1, 0, 0, 0},
    {874, catalog_kind_enum, 0, 99, 2, 1}, {817, catalog_kind_enum, 0, 84, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {884, catalog_kind_binding, 0, 0, 0, 4}, {913, catalog_kind_enum, 0, 101, 2, 5}, {827, catalog_kind_boolean, 0, 0, 0, 6},
    {835, catalog_kind_boolean, 0, 0, 0, 7}, {935, catalog_kind_component_id, 1, 0, 0, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {80, catalog_kind_dynamic_enum, 0, 103, 1, 2}, {946, catalog_kind_array, 7, 43, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {951, catalog_kind_dynamic_string, 1, 0, 0, 255}, {935, catalog_kind_component_id, 1, 0, 0, 255}, {975, catalog_kind_component_id, 1, 0, 0, 0},
    {983, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {997, catalog_kind_enum, 0, 104, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {935, catalog_kind_component_id, 1, 0, 0, 0}, {18, catalog_kind_enum, 0, 106, 3, 1},
    {1037, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {1044, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1056, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1064, catalog_kind_boolean, 0, 0, 0, 6}, {80, catalog_kind_dynamic_enum, 0, 109, 1, 7},
    {1086, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1092, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {1098, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 110, 4, 3}, {26, catalog_kind_number, 0, 0, 0, 4},
    {1145, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1154, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1164, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1086, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1092, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1164, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1086, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 114, 2, 1}, {1228, catalog_kind_array, 7, 78, 2, 2},
    {1092, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1251, catalog_kind_enum, 0, 116, 2, 4}, {1264, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1164, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1086, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1092, catalog_kind_string, 1, 0, 0, 255}, {1086, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1288, catalog_kind_number, 0, 0, 0, 1},
    {1292, catalog_kind_number, 1, 0, 0, 2}, {1092, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1296, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1164, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1092, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1309, catalog_kind_boolean, 0, 0, 0, 1}, {1320, catalog_kind_boolean, 0, 0, 0, 2}, {1288, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1292, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1086, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1164, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1092, catalog_kind_any, 1, 0, 0, 0}, {1092, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1354, catalog_kind_string, 1, 0, 0, 1}, {1092, catalog_kind_any, 1, 0, 0, 0}, {1288, catalog_kind_number, 0, 0, 0, 1},
    {1292, catalog_kind_number, 0, 0, 0, 2}, {1092, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1288, catalog_kind_number, 0, 0, 0, 1},
    {1292, catalog_kind_number, 0, 0, 0, 2}, {1092, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1092, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1092, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1402, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1411, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1092, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1433, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1402, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1411, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1092, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1457, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1092, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1475, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1480, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1484, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1488, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1492, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1497, catalog_kind_dynamic_string, 1, 0, 0, 6}, {103, catalog_kind_any, 1, 0, 0, 0},
    {1521, catalog_kind_array, 1, 0, 0, 0}, {1521, catalog_kind_array, 1, 0, 0, 0}, {1092, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1345, catalog_kind_validation, 5, 95, 1},
    {1362, catalog_kind_validation, 5, 96, 2}, {1368, catalog_kind_validation, 5, 98, 3}, {1375, catalog_kind_validation, 5, 101, 3},
    {1383, catalog_kind_validation, 5, 104, 1}, {1389, catalog_kind_string, 5, 105, 1}, {1420, catalog_kind_string, 5, 106, 3},
    {1442, catalog_kind_string, 5, 109, 4}, {1464, catalog_kind_string, 5, 113, 2}, {1503, catalog_kind_string, 5, 115, 7},
    {1513, catalog_kind_void, 13, 122, 1}, {1528, catalog_kind_boolean, 5, 123, 1}, {1532, catalog_kind_boolean, 5, 124, 1},
    {1535, catalog_kind_boolean, 5, 125, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{738, catalog_kind_child_list, 0}, {738, catalog_kind_child_list, 0},
    {738, catalog_kind_child_list, 0}, {935, catalog_kind_component_id, 0}, {957, catalog_kind_component_id, 0}, {975, catalog_kind_component_id, 0},
    {983, catalog_kind_component_id, 1}, {935, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{84, 1, 1.0, 0.0}};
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
    "{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],\"Butto"
    "n\":[\"juiShortcut\",\"juiBusy\",\"juiBusyOnPress\",\"juiTone\"],\"Icon\":[\"juiTone\"],\"Card\":[\"juiTone\"],\"Colum"
    "n\":[\"juiRows\",\"juiRowLines\"],\"List\":[\"juiSelection\",\"juiSelectionMode\",\"juiRows\",\"juiRowLines\"],\"Che"
    "ckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],\"DateTimeInput\":[\"disabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

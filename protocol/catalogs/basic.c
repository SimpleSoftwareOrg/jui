#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 45, 51, 58, 66, 74, 119, 127, 133, 138, 143, 157, 162, 169, 182, 196, 209, 222, 236,
    240, 250, 263, 274, 288, 293, 300, 306, 312, 319, 328, 333, 74, 339, 351, 360, 372, 379, 384, 389, 394, 405, 410, 419, 424, 429, 438, 448, 465,
    479, 485, 493, 500, 506, 512, 517, 523, 531, 538, 545, 550, 559, 565, 578, 587, 600, 605, 614, 622, 627, 634, 645, 659, 670, 681, 691, 66, 747,
    754, 758, 770, 783, 795, 801, 795, 747, 754, 801, 795, 747, 754, 770, 758, 783, 801, 747, 754, 795, 801, 834, 843, 877, 884, 843, 834, 990, 998,
    1006, 74, 1075, 1084, 1091, 1101, 1157, 1175, 1201, 1210};
static const CatalogType protocol_catalog_basic_types[] = {{98, 1, 0, 6, 0, 0, 0, 0, 0, 0}, {216, 1, 6, 5, 0, 0, 0, 0, 0, 0},
    {705, 1, 11, 3, 0, 0, 0, 0, 0, 0}, {720, 1, 14, 3, 0, 0, 0, 0, 0, 0}, {726, 1, 17, 3, 0, 0, 0, 0, 0, 0}, {823, 1, 20, 4, 0, 0, 0, 0, 0, 1},
    {827, 1, 24, 4, 0, 0, 0, 0, 1, 1}, {910, 1, 28, 6, 0, 0, 0, 0, 2, 1}, {921, 1, 34, 2, 0, 0, 0, 0, 3, 1}, {950, 1, 36, 2, 0, 0, 0, 0, 4, 1},
    {971, 1, 40, 3, 0, 0, 0, 0, 5, 2}, {982, 1, 43, 2, 0, 0, 0, 0, 7, 0}, {1044, 5, 45, 7, 0, 0, 0, 0, 7, 1}, {1138, 5, 52, 8, 0, 0, 0, 0, 8, 0},
    {1148, 5, 60, 4, 0, 0, 0, 0, 8, 0}, {1240, 5, 64, 8, 0, 0, 0, 0, 8, 0}, {1267, 5, 74, 7, 0, 0, 0, 0, 8, 0}, {1296, 5, 81, 8, 0, 0, 0, 0, 8, 0}};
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
    {738, catalog_kind_child_list, 1, 0, 0, 0}, {854, catalog_kind_enum, 0, 99, 2, 1}, {817, catalog_kind_enum, 0, 84, 4, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {864, catalog_kind_binding, 0, 0, 0, 4}, {893, catalog_kind_enum, 0, 101, 2, 5},
    {915, catalog_kind_component_id, 1, 0, 0, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {926, catalog_kind_array, 7, 38, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {931, catalog_kind_dynamic_string, 1, 0, 0, 255}, {915, catalog_kind_component_id, 1, 0, 0, 255},
    {955, catalog_kind_component_id, 1, 0, 0, 0}, {963, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {977, catalog_kind_enum, 0, 103, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {915, catalog_kind_component_id, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 105, 3, 1}, {1017, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {1024, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1036, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {80, catalog_kind_dynamic_enum, 0, 108, 1, 6},
    {1051, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1057, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {1063, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 109, 4, 3}, {26, catalog_kind_number, 0, 0, 0, 4},
    {1110, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1119, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1129, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1051, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1057, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1129, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1051, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 113, 2, 1}, {1193, catalog_kind_array, 7, 72, 2, 2},
    {1057, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1216, catalog_kind_enum, 0, 115, 2, 4}, {1229, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1129, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1051, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1057, catalog_kind_string, 1, 0, 0, 255}, {1051, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1253, catalog_kind_number, 0, 0, 0, 1},
    {1257, catalog_kind_number, 1, 0, 0, 2}, {1057, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1261, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1129, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1057, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1274, catalog_kind_boolean, 0, 0, 0, 1}, {1285, catalog_kind_boolean, 0, 0, 0, 2}, {1253, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1257, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1051, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1129, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1057, catalog_kind_any, 1, 0, 0, 0}, {1057, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1319, catalog_kind_string, 1, 0, 0, 1}, {1057, catalog_kind_any, 1, 0, 0, 0}, {1253, catalog_kind_number, 0, 0, 0, 1},
    {1257, catalog_kind_number, 0, 0, 0, 2}, {1057, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1253, catalog_kind_number, 0, 0, 0, 1},
    {1257, catalog_kind_number, 0, 0, 0, 2}, {1057, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1057, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1057, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1367, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1376, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1057, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1398, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1367, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1376, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1057, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1422, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1057, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1440, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1445, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1449, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1453, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1457, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1462, catalog_kind_dynamic_string, 1, 0, 0, 6}, {103, catalog_kind_any, 1, 0, 0, 0},
    {1486, catalog_kind_array, 1, 0, 0, 0}, {1486, catalog_kind_array, 1, 0, 0, 0}, {1057, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1310, catalog_kind_validation, 5, 89, 1},
    {1327, catalog_kind_validation, 5, 90, 2}, {1333, catalog_kind_validation, 5, 92, 3}, {1340, catalog_kind_validation, 5, 95, 3},
    {1348, catalog_kind_validation, 5, 98, 1}, {1354, catalog_kind_string, 5, 99, 1}, {1385, catalog_kind_string, 5, 100, 3},
    {1407, catalog_kind_string, 5, 103, 4}, {1429, catalog_kind_string, 5, 107, 2}, {1468, catalog_kind_string, 5, 109, 7},
    {1478, catalog_kind_void, 13, 116, 1}, {1493, catalog_kind_boolean, 5, 117, 1}, {1497, catalog_kind_boolean, 5, 118, 1},
    {1500, catalog_kind_boolean, 5, 119, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{738, catalog_kind_child_list, 0}, {738, catalog_kind_child_list, 0},
    {738, catalog_kind_child_list, 0}, {915, catalog_kind_component_id, 0}, {937, catalog_kind_component_id, 0}, {955, catalog_kind_component_id, 0},
    {963, catalog_kind_component_id, 1}, {915, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{78, 1, 1.0, 0.0}};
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
    "{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],\"Butto"
    "n\":[\"juiShortcut\",\"juiBusy\",\"juiTone\"],\"Icon\":[\"juiTone\"],\"List\":[\"juiSelection\",\"juiSelectionMode\"]"
    ",\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],\"DateTimeInput\":[\"disable"
    "d\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

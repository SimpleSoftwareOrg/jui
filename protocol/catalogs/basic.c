#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 45, 51, 58, 66, 74, 119, 127, 133, 138, 143, 157, 162, 169, 182, 196, 209, 222, 236,
    240, 250, 263, 274, 288, 293, 300, 306, 312, 319, 328, 333, 74, 339, 351, 360, 372, 379, 384, 389, 394, 405, 410, 419, 424, 429, 438, 448, 465,
    479, 485, 493, 500, 506, 512, 517, 523, 531, 538, 545, 550, 559, 565, 578, 587, 600, 605, 614, 622, 627, 634, 645, 659, 670, 681, 691, 66, 747,
    754, 758, 770, 783, 795, 801, 795, 747, 754, 801, 795, 747, 754, 770, 758, 783, 801, 747, 754, 795, 801, 842, 851, 885, 892, 851, 842, 998, 1006,
    1014, 74, 1098, 1107, 1114, 1124, 1180, 1198, 1224, 1233};
static const CatalogType protocol_catalog_basic_types[] = {{98, 1, 0, 6, 0, 0, 0, 0, 0, 0}, {216, 1, 6, 5, 0, 0, 0, 0, 0, 0},
    {705, 1, 11, 3, 0, 0, 0, 0, 0, 0}, {720, 1, 14, 3, 0, 0, 0, 0, 0, 0}, {726, 1, 17, 3, 0, 0, 0, 0, 0, 0}, {823, 1, 20, 4, 0, 0, 0, 0, 0, 1},
    {835, 1, 24, 5, 0, 0, 0, 0, 1, 1}, {918, 1, 29, 7, 0, 0, 0, 0, 2, 1}, {929, 1, 36, 2, 0, 0, 0, 0, 3, 1}, {958, 1, 38, 2, 0, 0, 0, 0, 4, 1},
    {979, 1, 42, 3, 0, 0, 0, 0, 5, 2}, {990, 1, 45, 2, 0, 0, 0, 0, 7, 0}, {1067, 5, 47, 8, 0, 0, 0, 0, 7, 1}, {1161, 5, 55, 8, 0, 0, 0, 0, 8, 0},
    {1171, 5, 63, 4, 0, 0, 0, 0, 8, 0}, {1263, 5, 67, 8, 0, 0, 0, 0, 8, 0}, {1290, 5, 77, 7, 0, 0, 0, 0, 8, 0}, {1319, 5, 84, 8, 0, 0, 0, 0, 8, 0}};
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
    {827, catalog_kind_boolean, 0, 0, 0, 4}, {738, catalog_kind_child_list, 1, 0, 0, 0}, {862, catalog_kind_enum, 0, 99, 2, 1},
    {817, catalog_kind_enum, 0, 84, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {872, catalog_kind_binding, 0, 0, 0, 4},
    {901, catalog_kind_enum, 0, 101, 2, 5}, {827, catalog_kind_boolean, 0, 0, 0, 6}, {923, catalog_kind_component_id, 1, 0, 0, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {934, catalog_kind_array, 7, 40, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {939, catalog_kind_dynamic_string, 1, 0, 0, 255}, {923, catalog_kind_component_id, 1, 0, 0, 255}, {963, catalog_kind_component_id, 1, 0, 0, 0},
    {971, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {985, catalog_kind_enum, 0, 103, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {923, catalog_kind_component_id, 1, 0, 0, 0}, {18, catalog_kind_enum, 0, 105, 3, 1},
    {1025, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {1032, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1044, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1052, catalog_kind_boolean, 0, 0, 0, 6}, {80, catalog_kind_dynamic_enum, 0, 108, 1, 7},
    {1074, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1080, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {1086, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 109, 4, 3}, {26, catalog_kind_number, 0, 0, 0, 4},
    {1133, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1142, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1152, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1074, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1080, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1152, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1074, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 113, 2, 1}, {1216, catalog_kind_array, 7, 75, 2, 2},
    {1080, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1239, catalog_kind_enum, 0, 115, 2, 4}, {1252, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1152, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1074, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1080, catalog_kind_string, 1, 0, 0, 255}, {1074, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1276, catalog_kind_number, 0, 0, 0, 1},
    {1280, catalog_kind_number, 1, 0, 0, 2}, {1080, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1284, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1152, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1080, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1297, catalog_kind_boolean, 0, 0, 0, 1}, {1308, catalog_kind_boolean, 0, 0, 0, 2}, {1276, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1280, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1074, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1152, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1080, catalog_kind_any, 1, 0, 0, 0}, {1080, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1342, catalog_kind_string, 1, 0, 0, 1}, {1080, catalog_kind_any, 1, 0, 0, 0}, {1276, catalog_kind_number, 0, 0, 0, 1},
    {1280, catalog_kind_number, 0, 0, 0, 2}, {1080, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1276, catalog_kind_number, 0, 0, 0, 1},
    {1280, catalog_kind_number, 0, 0, 0, 2}, {1080, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1080, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1080, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1390, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1399, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1080, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1421, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1390, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1399, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1080, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1445, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1080, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1463, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1468, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1472, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1476, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1480, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1485, catalog_kind_dynamic_string, 1, 0, 0, 6}, {103, catalog_kind_any, 1, 0, 0, 0},
    {1509, catalog_kind_array, 1, 0, 0, 0}, {1509, catalog_kind_array, 1, 0, 0, 0}, {1080, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1333, catalog_kind_validation, 5, 92, 1},
    {1350, catalog_kind_validation, 5, 93, 2}, {1356, catalog_kind_validation, 5, 95, 3}, {1363, catalog_kind_validation, 5, 98, 3},
    {1371, catalog_kind_validation, 5, 101, 1}, {1377, catalog_kind_string, 5, 102, 1}, {1408, catalog_kind_string, 5, 103, 3},
    {1430, catalog_kind_string, 5, 106, 4}, {1452, catalog_kind_string, 5, 110, 2}, {1491, catalog_kind_string, 5, 112, 7},
    {1501, catalog_kind_void, 13, 119, 1}, {1516, catalog_kind_boolean, 5, 120, 1}, {1520, catalog_kind_boolean, 5, 121, 1},
    {1523, catalog_kind_boolean, 5, 122, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{738, catalog_kind_child_list, 0}, {738, catalog_kind_child_list, 0},
    {738, catalog_kind_child_list, 0}, {923, catalog_kind_component_id, 0}, {945, catalog_kind_component_id, 0}, {963, catalog_kind_component_id, 0},
    {971, catalog_kind_component_id, 1}, {923, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{81, 1, 1.0, 0.0}};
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
    "n\":[\"juiShortcut\",\"juiBusy\",\"juiBusyOnPress\",\"juiTone\"],\"Icon\":[\"juiTone\"],\"Column\":[\"juiRows\"],\"Lis"
    "t\":[\"juiSelection\",\"juiSelectionMode\",\"juiRows\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"]"
    ",\"Slider\":[\"disabled\"],\"DateTimeInput\":[\"disabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

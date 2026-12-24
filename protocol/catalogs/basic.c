#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 66, 74, 80, 85, 90, 104, 109, 116, 129, 143, 156, 169, 183, 187, 197, 210, 221, 235,
    240, 247, 253, 259, 266, 275, 280, 286, 292, 304, 313, 325, 332, 337, 342, 347, 358, 363, 372, 377, 382, 391, 401, 418, 432, 438, 446, 453, 459,
    465, 470, 476, 484, 491, 498, 503, 512, 518, 531, 540, 553, 558, 567, 575, 580, 587, 598, 612, 623, 634, 644, 653, 708, 715, 719, 731, 744, 756,
    762, 756, 708, 715, 762, 756, 708, 715, 731, 719, 744, 762, 708, 715, 756, 762, 795, 804, 838, 845, 804, 795, 951, 959, 967, 1036, 1045, 1052,
    1062, 1118, 1136, 1162, 1171};
static const CatalogType protocol_catalog_basic_types[] = {{45, 1, 0, 4, 0, 0, 0, 0, 0, 0}, {163, 1, 4, 5, 0, 0, 0, 0, 0, 0},
    {666, 1, 9, 2, 0, 0, 0, 0, 0, 0}, {681, 1, 11, 3, 0, 0, 0, 0, 0, 0}, {687, 1, 14, 3, 0, 0, 0, 0, 0, 0}, {784, 1, 17, 4, 0, 0, 0, 0, 0, 1},
    {788, 1, 21, 4, 0, 0, 0, 0, 1, 1}, {871, 1, 25, 6, 0, 0, 0, 0, 2, 1}, {882, 1, 31, 2, 0, 0, 0, 0, 3, 1}, {911, 1, 33, 2, 0, 0, 0, 0, 4, 1},
    {932, 1, 37, 3, 0, 0, 0, 0, 5, 2}, {943, 1, 40, 2, 0, 0, 0, 0, 7, 0}, {1005, 5, 42, 6, 0, 0, 0, 0, 7, 1}, {1099, 5, 48, 8, 0, 0, 0, 0, 8, 0},
    {1109, 5, 56, 4, 0, 0, 0, 0, 8, 0}, {1201, 5, 60, 8, 0, 0, 0, 0, 8, 0}, {1228, 5, 70, 7, 0, 0, 0, 0, 8, 0}, {1257, 5, 77, 8, 0, 0, 0, 0, 8, 0}};
static const CatalogProperty protocol_catalog_basic_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 0, 2, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {33, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {50, catalog_kind_dynamic_string, 1, 0, 0, 0}, {54, catalog_kind_dynamic_string, 0, 0, 0, 1}, {100, catalog_kind_enum, 0, 2, 5, 2},
    {18, catalog_kind_enum, 0, 7, 6, 3}, {26, catalog_kind_number, 0, 0, 0, 4}, {661, catalog_kind_dynamic_enum, 1, 13, 59, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {50, catalog_kind_dynamic_string, 1, 0, 0, 0}, {671, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {26, catalog_kind_number, 0, 0, 0, 2}, {50, catalog_kind_dynamic_string, 1, 0, 0, 0}, {54, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {26, catalog_kind_number, 0, 0, 0, 2}, {699, catalog_kind_child_list, 1, 0, 0, 0}, {770, catalog_kind_enum, 0, 72, 7, 1},
    {778, catalog_kind_enum, 0, 79, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {699, catalog_kind_child_list, 1, 0, 0, 0},
    {770, catalog_kind_enum, 0, 83, 7, 1}, {778, catalog_kind_enum, 0, 90, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {699, catalog_kind_child_list, 1, 0, 0, 0}, {815, catalog_kind_enum, 0, 94, 2, 1}, {778, catalog_kind_enum, 0, 79, 4, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {825, catalog_kind_binding, 0, 0, 0, 4}, {854, catalog_kind_enum, 0, 96, 2, 5},
    {876, catalog_kind_component_id, 1, 0, 0, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {887, catalog_kind_array, 7, 35, 2, 0},
    {26, catalog_kind_number, 0, 0, 0, 1}, {892, catalog_kind_dynamic_string, 1, 0, 0, 255}, {876, catalog_kind_component_id, 1, 0, 0, 255},
    {916, catalog_kind_component_id, 1, 0, 0, 0}, {924, catalog_kind_component_id, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2},
    {938, catalog_kind_enum, 0, 98, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {876, catalog_kind_component_id, 1, 0, 0, 0},
    {18, catalog_kind_enum, 0, 100, 3, 1}, {978, catalog_kind_action, 1, 0, 0, 2}, {26, catalog_kind_number, 0, 0, 0, 3},
    {985, catalog_kind_dynamic_string, 0, 0, 0, 4}, {997, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1012, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1018, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1024, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 103, 4, 3},
    {26, catalog_kind_number, 0, 0, 0, 4}, {1071, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1080, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1090, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1012, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1018, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1090, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1012, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 107, 2, 1}, {1154, catalog_kind_array, 7, 68, 2, 2},
    {1018, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1177, catalog_kind_enum, 0, 109, 2, 4}, {1190, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1090, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1012, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1018, catalog_kind_string, 1, 0, 0, 255}, {1012, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1214, catalog_kind_number, 0, 0, 0, 1},
    {1218, catalog_kind_number, 1, 0, 0, 2}, {1018, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1222, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1090, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1018, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1235, catalog_kind_boolean, 0, 0, 0, 1}, {1246, catalog_kind_boolean, 0, 0, 0, 2}, {1214, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1218, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1012, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1090, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1018, catalog_kind_any, 1, 0, 0, 0}, {1018, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1280, catalog_kind_string, 1, 0, 0, 1}, {1018, catalog_kind_any, 1, 0, 0, 0}, {1214, catalog_kind_number, 0, 0, 0, 1},
    {1218, catalog_kind_number, 0, 0, 0, 2}, {1018, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1214, catalog_kind_number, 0, 0, 0, 1},
    {1218, catalog_kind_number, 0, 0, 0, 2}, {1018, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1018, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1018, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1328, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1337, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1018, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1359, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1328, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1337, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1018, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1383, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1018, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1401, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1406, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1410, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1414, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1418, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1423, catalog_kind_dynamic_string, 1, 0, 0, 6}, {50, catalog_kind_any, 1, 0, 0, 0},
    {1447, catalog_kind_array, 1, 0, 0, 0}, {1447, catalog_kind_array, 1, 0, 0, 0}, {1018, catalog_kind_dynamic_boolean, 1, 0, 0, 0}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1271, catalog_kind_validation, 5, 85, 1},
    {1288, catalog_kind_validation, 5, 86, 2}, {1294, catalog_kind_validation, 5, 88, 3}, {1301, catalog_kind_validation, 5, 91, 3},
    {1309, catalog_kind_validation, 5, 94, 1}, {1315, catalog_kind_string, 5, 95, 1}, {1346, catalog_kind_string, 5, 96, 3},
    {1368, catalog_kind_string, 5, 99, 4}, {1390, catalog_kind_string, 5, 103, 2}, {1429, catalog_kind_string, 5, 105, 7},
    {1439, catalog_kind_void, 13, 112, 1}, {1454, catalog_kind_boolean, 5, 113, 1}, {1458, catalog_kind_boolean, 5, 114, 1},
    {1461, catalog_kind_boolean, 5, 115, 1}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{699, catalog_kind_child_list, 0}, {699, catalog_kind_child_list, 0},
    {699, catalog_kind_child_list, 0}, {876, catalog_kind_component_id, 0}, {898, catalog_kind_component_id, 0}, {916, catalog_kind_component_id, 0},
    {924, catalog_kind_component_id, 1}, {876, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{74, 1, 1.0, 0.0}};
static const char protocol_catalog_basic_strings[] =
    "text" "\000"
    "caption" "\000"
    "body" "\000"
    "variant" "\000"
    "weight" "\000"
    "juiVerbatim" "\000"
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
    "{\"Text\":[\"juiVerbatim\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],\"Button\":[\"juiShortcut\",\"jui"
    "Busy\"],\"List\":[\"juiSelection\",\"juiSelectionMode\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\""
    "],\"Slider\":[\"disabled\"],\"DateTimeInput\":[\"disabled\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 14, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_basic_names[] = {5, 13, 45, 51, 58, 66, 74, 98, 104, 140, 148, 154, 159, 164, 178, 183, 190, 203, 217, 230,
    243, 257, 261, 271, 284, 295, 309, 314, 321, 327, 333, 340, 349, 354, 74, 360, 372, 381, 393, 400, 405, 410, 415, 426, 431, 440, 445, 450, 459,
    469, 486, 500, 506, 514, 521, 527, 533, 538, 544, 552, 559, 566, 571, 580, 586, 599, 608, 621, 626, 635, 643, 648, 655, 666, 680, 691, 702, 712,
    66, 768, 775, 779, 791, 804, 816, 822, 816, 768, 775, 822, 816, 768, 775, 791, 779, 804, 822, 768, 775, 816, 822, 884, 893, 927, 934, 66, 893,
    884, 1034, 1042, 1050, 74, 1134, 1143, 1150, 1160, 1216, 1234, 1260, 1269};
static const CatalogType protocol_catalog_basic_types[] = {{119, 1, 0, 7, 0, 0, 0, 0, 0, 0}, {237, 1, 7, 5, 0, 0, 0, 0, 0, 0},
    {726, 1, 12, 3, 0, 0, 0, 0, 0, 0}, {741, 1, 15, 3, 0, 0, 0, 0, 0, 0}, {747, 1, 18, 3, 0, 0, 0, 0, 0, 0}, {844, 1, 21, 4, 0, 0, 0, 0, 0, 1},
    {877, 1, 25, 7, 0, 0, 0, 0, 1, 1}, {960, 1, 32, 8, 0, 0, 0, 0, 2, 1}, {971, 1, 40, 3, 0, 0, 0, 0, 3, 1}, {994, 1, 43, 2, 0, 0, 0, 0, 4, 1},
    {1015, 1, 47, 3, 0, 0, 0, 0, 5, 2}, {1026, 1, 50, 2, 0, 0, 0, 0, 7, 0}, {1103, 5, 52, 8, 0, 0, 0, 0, 7, 1}, {1197, 5, 60, 8, 0, 0, 0, 0, 8, 0},
    {1207, 5, 68, 4, 0, 0, 0, 0, 8, 0}, {1299, 5, 72, 8, 0, 0, 0, 0, 8, 0}, {1326, 5, 82, 7, 0, 0, 0, 0, 8, 0}, {1355, 5, 89, 8, 0, 0, 0, 0, 8, 0}};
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
    {868, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {759, catalog_kind_child_list, 1, 0, 0, 0}, {904, catalog_kind_enum, 0, 101, 2, 1},
    {838, catalog_kind_enum, 0, 86, 4, 2}, {26, catalog_kind_number, 0, 0, 0, 3}, {914, catalog_kind_binding, 0, 0, 0, 4},
    {943, catalog_kind_enum, 0, 103, 2, 5}, {848, catalog_kind_boolean, 0, 0, 0, 6}, {856, catalog_kind_boolean, 0, 0, 0, 7},
    {965, catalog_kind_component_id, 1, 0, 0, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {80, catalog_kind_dynamic_enum, 0, 105, 1, 2},
    {976, catalog_kind_array, 7, 45, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1}, {98, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {965, catalog_kind_component_id, 1, 0, 0, 255}, {999, catalog_kind_component_id, 1, 0, 0, 0}, {1007, catalog_kind_component_id, 1, 0, 0, 1},
    {26, catalog_kind_number, 0, 0, 0, 2}, {1021, catalog_kind_enum, 0, 106, 2, 0}, {26, catalog_kind_number, 0, 0, 0, 1},
    {965, catalog_kind_component_id, 1, 0, 0, 0}, {18, catalog_kind_enum, 0, 108, 3, 1}, {1061, catalog_kind_action, 1, 0, 0, 2},
    {26, catalog_kind_number, 0, 0, 0, 3}, {1068, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1080, catalog_kind_dynamic_boolean, 0, 0, 0, 5},
    {1088, catalog_kind_boolean, 0, 0, 0, 6}, {80, catalog_kind_dynamic_enum, 0, 111, 1, 7}, {1110, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1116, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1122, catalog_kind_dynamic_string, 0, 0, 0, 2}, {18, catalog_kind_enum, 0, 112, 4, 3},
    {26, catalog_kind_number, 0, 0, 0, 4}, {1169, catalog_kind_dynamic_boolean, 0, 0, 0, 5}, {1178, catalog_kind_dynamic_number, 0, 0, 0, 6},
    {1188, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1110, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1116, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {26, catalog_kind_number, 0, 0, 0, 2}, {1188, catalog_kind_dynamic_boolean, 0, 0, 0, 3},
    {1110, catalog_kind_dynamic_string, 0, 0, 0, 0}, {18, catalog_kind_enum, 0, 116, 2, 1}, {1252, catalog_kind_array, 7, 80, 2, 2},
    {1116, catalog_kind_dynamic_string_list, 1, 0, 0, 3}, {1275, catalog_kind_enum, 0, 118, 2, 4}, {1288, catalog_kind_boolean, 0, 0, 0, 5},
    {26, catalog_kind_number, 0, 0, 0, 6}, {1188, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1110, catalog_kind_dynamic_string, 1, 0, 0, 255},
    {1116, catalog_kind_string, 1, 0, 0, 255}, {1110, catalog_kind_dynamic_string, 0, 0, 0, 0}, {1312, catalog_kind_number, 0, 0, 0, 1},
    {1316, catalog_kind_number, 1, 0, 0, 2}, {1116, catalog_kind_dynamic_number, 1, 0, 0, 3}, {1320, catalog_kind_number, 0, 0, 0, 4},
    {26, catalog_kind_number, 0, 0, 0, 5}, {1188, catalog_kind_dynamic_boolean, 0, 0, 0, 6}, {1116, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1333, catalog_kind_boolean, 0, 0, 0, 1}, {1344, catalog_kind_boolean, 0, 0, 0, 2}, {1312, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {1316, catalog_kind_dynamic_string, 0, 0, 0, 4}, {1110, catalog_kind_dynamic_string, 0, 0, 0, 5}, {26, catalog_kind_number, 0, 0, 0, 6},
    {1188, catalog_kind_dynamic_boolean, 0, 0, 0, 7}, {1116, catalog_kind_any, 1, 0, 0, 0}, {1116, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1378, catalog_kind_string, 1, 0, 0, 1}, {1116, catalog_kind_any, 1, 0, 0, 0}, {1312, catalog_kind_number, 0, 0, 0, 1},
    {1316, catalog_kind_number, 0, 0, 0, 2}, {1116, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1312, catalog_kind_number, 0, 0, 0, 1},
    {1316, catalog_kind_number, 0, 0, 0, 2}, {1116, catalog_kind_dynamic_string, 1, 0, 0, 0}, {1116, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {1116, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1426, catalog_kind_dynamic_number, 0, 0, 0, 1},
    {1435, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1116, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1457, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1426, catalog_kind_dynamic_number, 0, 0, 0, 2},
    {1435, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {1116, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1481, catalog_kind_dynamic_string, 1, 0, 0, 1}, {1116, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1499, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1504, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1508, catalog_kind_dynamic_string, 0, 0, 0, 3}, {1512, catalog_kind_dynamic_string, 0, 0, 0, 4},
    {1516, catalog_kind_dynamic_string, 0, 0, 0, 5}, {1521, catalog_kind_dynamic_string, 1, 0, 0, 6}, {124, catalog_kind_any, 1, 0, 0, 0},
    {1545, catalog_kind_array, 1, 0, 0, 0}, {1545, catalog_kind_array, 1, 0, 0, 0}, {1116, catalog_kind_dynamic_boolean, 1, 0, 0, 0},
    {1563, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {1563, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {1563, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {1563, catalog_kind_dynamic_number, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_number, 1, 0, 0, 1},
    {1426, catalog_kind_dynamic_number, 0, 0, 0, 2}, {1608, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {1613, catalog_kind_dynamic_number, 1, 0, 0, 1}, {1426, catalog_kind_dynamic_number, 0, 0, 0, 2}, {1563, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1565, catalog_kind_dynamic_value, 1, 0, 0, 1}, {1563, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_value, 1, 0, 0, 1},
    {1563, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_value, 1, 0, 0, 1}, {1563, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1565, catalog_kind_dynamic_value, 1, 0, 0, 1}, {1563, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1565, catalog_kind_dynamic_value, 1, 0, 0, 1},
    {1545, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1677, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1683, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {1689, catalog_kind_dynamic_value, 0, 0, 0, 3}, {1545, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1677, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {1683, catalog_kind_dynamic_string, 0, 0, 0, 2}, {1689, catalog_kind_dynamic_value, 0, 0, 0, 3}, {1545, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1677, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1683, catalog_kind_dynamic_string, 0, 0, 0, 2}, {1689, catalog_kind_dynamic_value, 0, 0, 0, 3},
    {1545, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1683, catalog_kind_dynamic_string, 0, 0, 0, 1}, {1689, catalog_kind_dynamic_value, 0, 0, 0, 2},
    {1731, catalog_kind_dynamic_boolean, 1, 0, 0, 0}, {1734, catalog_kind_dynamic_value, 0, 0, 0, 1}, {1739, catalog_kind_dynamic_value, 0, 0, 0, 2},
    {1744, catalog_kind_dynamic_value, 0, 0, 0, 3}, {1116, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1762, catalog_kind_dynamic_value, 1, 0, 0, 1},
    {1767, catalog_kind_dynamic_value, 0, 0, 0, 2}, {1116, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1767, catalog_kind_dynamic_value, 1, 0, 0, 1},
    {1116, catalog_kind_dynamic_value, 1, 0, 0, 0}, {1457, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {1435, catalog_kind_dynamic_boolean, 0, 0, 0, 2}, {1116, catalog_kind_dynamic_value, 1, 0, 0, 0},
    {1426, catalog_kind_dynamic_number, 0, 0, 0, 1}, {1435, catalog_kind_dynamic_boolean, 0, 0, 0, 2}};
static const CatalogFunction protocol_catalog_basic_functions[] = {{1369, catalog_kind_validation, 5, 97, 1},
    {1386, catalog_kind_validation, 5, 98, 2}, {1392, catalog_kind_validation, 5, 100, 3}, {1399, catalog_kind_validation, 5, 103, 3},
    {1407, catalog_kind_validation, 5, 106, 1}, {1413, catalog_kind_string, 5, 107, 1}, {1444, catalog_kind_string, 5, 108, 3},
    {1466, catalog_kind_string, 5, 111, 4}, {1488, catalog_kind_string, 5, 115, 2}, {1527, catalog_kind_string, 5, 117, 7},
    {1537, catalog_kind_void, 13, 124, 1}, {1552, catalog_kind_boolean, 5, 125, 1}, {1556, catalog_kind_boolean, 5, 126, 1},
    {1559, catalog_kind_boolean, 5, 127, 1}, {1567, catalog_kind_number, 5, 128, 2}, {1574, catalog_kind_number, 5, 130, 2},
    {1586, catalog_kind_number, 5, 132, 2}, {1598, catalog_kind_number, 5, 134, 3}, {1619, catalog_kind_number, 5, 137, 3},
    {1628, catalog_kind_boolean, 5, 140, 2}, {1637, catalog_kind_boolean, 5, 142, 2}, {1645, catalog_kind_boolean, 5, 144, 2},
    {1656, catalog_kind_boolean, 5, 146, 2}, {1667, catalog_kind_boolean, 5, 148, 2}, {1692, catalog_kind_number, 5, 150, 4},
    {1699, catalog_kind_any, 5, 154, 4}, {1711, catalog_kind_any, 5, 158, 4}, {1722, catalog_kind_number, 5, 162, 3},
    {1752, catalog_kind_any, 5, 165, 4}, {1777, catalog_kind_any, 5, 169, 3}, {1785, catalog_kind_any, 5, 172, 2},
    {1794, catalog_kind_string, 5, 174, 3}, {1803, catalog_kind_string, 5, 177, 3}};
static const CatalogLocation protocol_catalog_basic_locations[] = {{759, catalog_kind_child_list, 0}, {759, catalog_kind_child_list, 0},
    {759, catalog_kind_child_list, 0}, {965, catalog_kind_component_id, 0}, {981, catalog_kind_component_id, 0}, {999, catalog_kind_component_id, 0},
    {1007, catalog_kind_component_id, 1}, {965, catalog_kind_component_id, 0}};
static const CatalogBound protocol_catalog_basic_bounds[] = {{86, 1, 1.0, 0.0}};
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
    "juiShown" "\000"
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
    "a" "\000"
    "b" "\000"
    "juiAdd" "\000"
    "juiSubtract" "\000"
    "juiMultiply" "\000"
    "juiDivide" "\000"
    "part" "\000"
    "whole" "\000"
    "juiShare" "\000"
    "juiEqual" "\000"
    "juiLess" "\000"
    "juiGreater" "\000"
    "juiAtLeast" "\000"
    "juiAtMost" "\000"
    "field" "\000"
    "where" "\000"
    "is" "\000"
    "juiSum" "\000"
    "juiSmallest" "\000"
    "juiLargest" "\000"
    "juiCount" "\000"
    "if" "\000"
    "then" "\000"
    "else" "\000"
    "unknown" "\000"
    "juiChoose" "\000"
    "from" "\000"
    "otherwise" "\000"
    "juiPick" "\000"
    "juiKnown" "\000"
    "juiMoney" "\000"
    "juiNumber" "\000"
    "";
const char protocol_catalog_basic_extensions[] =
    "{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\",\"juiSize\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disable"
    "d\"],\"Button\":[\"juiShortcut\",\"juiBusy\",\"juiBusyOnPress\",\"juiTone\"],\"Icon\":[\"juiTone\"],\"Card\":[\"juiTon"
    "e\"],\"Column\":[\"juiRows\",\"juiRowLines\",\"juiShown\"],\"List\":[\"juiSelection\",\"juiSelectionMode\",\"juiRows"
    "\",\"juiRowLines\"],\"CheckBox\":[\"disabled\"],\"ChoicePicker\":[\"disabled\"],\"Slider\":[\"disabled\"],\"DateTime"
    "Input\":[\"disabled\"],\"functions\":[\"juiAdd\",\"juiSubtract\",\"juiMultiply\",\"juiDivide\",\"juiShare\",\"juiEqu"
    "al\",\"juiLess\",\"juiGreater\",\"juiAtLeast\",\"juiAtMost\",\"juiSum\",\"juiSmallest\",\"juiLargest\",\"juiCount\",\""
    "juiChoose\",\"juiPick\",\"juiKnown\",\"juiMoney\",\"juiNumber\"]}";
const ProtocolCatalog protocol_catalog_basic = {"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "1.0",
    protocol_catalog_basic_strings, protocol_catalog_basic_names, protocol_catalog_basic_types, protocol_catalog_basic_properties,
    protocol_catalog_basic_functions, 18, 33, 0, protocol_catalog_basic_locations, 0x4d625000da803693u, NULL, NULL, NULL, NULL,
    protocol_catalog_basic_bounds, 1};

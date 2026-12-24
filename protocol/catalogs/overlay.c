#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_overlay_names[] = {45, 52, 67, 73, 79, 52, 130, 135, 143, 151, 210, 224, 228, 238, 251, 262, 276, 281, 288,
    294, 300, 307, 316, 321, 151, 327, 339, 348, 360, 367, 372, 130, 377, 388, 393, 402, 407, 412, 421, 431, 448, 462, 468, 476, 483, 489, 495, 500,
    506, 514, 521, 528, 533, 542, 548, 561, 570, 583, 588, 597, 605, 610, 617, 628, 642, 653, 664, 674, 143};
static const CatalogType protocol_catalog_overlay_types[] = {{38, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {61, 1, 5, 5, 0, 0, 0, 0, 1, 1},
    {95, 1, 10, 4, 0, 0, 0, 0, 2, 1}, {114, 1, 14, 4, 0, 0, 0, 0, 3, 1}, {193, 1, 18, 7, 0, 0, 0, 0, 4, 0}, {199, 1, 25, 4, 0, 0, 0, 0, 4, 1},
    {709, 1, 29, 6, 0, 0, 0, 0, 5, 0}, {718, 1, 35, 2, 0, 0, 0, 0, 5, 1}};
static const CatalogProperty protocol_catalog_overlay_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {6, catalog_kind_dynamic_boolean, 1, 0, 0, 1}, {11, catalog_kind_boolean, 0, 0, 0, 2}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {6, catalog_kind_dynamic_boolean, 1, 0, 0, 1},
    {56, catalog_kind_enum, 0, 0, 2, 2}, {22, catalog_kind_child_list, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_boolean, 0, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {103, catalog_kind_dynamic_string, 1, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1},
    {108, catalog_kind_component_id, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7}, {122, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {157, catalog_kind_enum, 0, 6, 4, 1}, {6, catalog_kind_dynamic_boolean, 1, 0, 0, 2}, {165, catalog_kind_number, 0, 0, 0, 3},
    {174, catalog_kind_dynamic_string, 0, 0, 0, 4}, {186, catalog_kind_action, 0, 0, 0, 5}, {31, catalog_kind_number, 0, 0, 0, 7},
    {6, catalog_kind_dynamic_boolean, 0, 0, 0, 0}, {85, catalog_kind_enum, 0, 2, 4, 1}, {22, catalog_kind_child_list, 1, 0, 0, 255},
    {31, catalog_kind_number, 0, 0, 0, 7}, {204, catalog_kind_dynamic_string, 1, 0, 0, 0}, {683, catalog_kind_enum, 0, 10, 59, 1},
    {688, catalog_kind_dynamic_string, 0, 0, 0, 2}, {697, catalog_kind_boolean, 0, 0, 0, 3}, {186, catalog_kind_action, 1, 0, 0, 4},
    {31, catalog_kind_number, 0, 0, 0, 7}, {22, catalog_kind_child_list, 1, 0, 0, 255}, {31, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_overlay_locations[] = {{22, catalog_kind_child_list, 3}, {22, catalog_kind_child_list, 3},
    {22, catalog_kind_child_list, 2}, {108, catalog_kind_component_id, 2}, {22, catalog_kind_child_list, 2}, {22, catalog_kind_child_list, 0}};
static const CatalogBound protocol_catalog_overlay_bounds[] = {{21, 1, 0.0, 0.0}};
static const char protocol_catalog_overlay_strings[] =
    "title" "\000"
    "open" "\000"
    "persistent" "\000"
    "children" "\000"
    "weight" "\000"
    "Dialog" "\000"
    "bottom" "\000"
    "end" "\000"
    "side" "\000"
    "Sheet" "\000"
    "below" "\000"
    "above" "\000"
    "start" "\000"
    "placement" "\000"
    "Popover" "\000"
    "text" "\000"
    "child" "\000"
    "Tooltip" "\000"
    "message" "\000"
    "info" "\000"
    "success" "\000"
    "warning" "\000"
    "error" "\000"
    "variant" "\000"
    "duration" "\000"
    "actionLabel" "\000"
    "action" "\000"
    "Toast" "\000"
    "Menu" "\000"
    "label" "\000"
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
    "icon" "\000"
    "shortcut" "\000"
    "destructive" "\000"
    "MenuItem" "\000"
    "ContextMenu" "\000"
    "";
const ProtocolCatalog protocol_catalog_overlay = {"io.github.simplesoftwareorg.jui.overlay.v1", "1.0", protocol_catalog_overlay_strings,
    protocol_catalog_overlay_names, protocol_catalog_overlay_types, protocol_catalog_overlay_properties, NULL, 8, 0, 4,
    protocol_catalog_overlay_locations, 0x844f5fb5ef74298au, NULL, NULL, NULL, NULL, protocol_catalog_overlay_bounds, 1};

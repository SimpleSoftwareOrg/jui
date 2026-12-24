#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_nav_names[] = {49, 63, 67, 77, 90, 101, 115, 120, 127, 133, 139, 146, 155, 160, 166, 172, 184, 193, 205, 212,
    217, 222, 227, 238, 243, 252, 257, 262, 271, 281, 298, 312, 318, 326, 333, 339, 345, 350, 356, 364, 371, 378, 383, 392, 398, 411, 420, 433, 438,
    447, 455, 460, 467, 478, 492, 503, 514, 524, 533, 589, 599, 625, 631, 668, 679, 698, 166, 706};
static const CatalogType protocol_catalog_nav_types[] = {{35, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {559, 1, 5, 6, 0, 0, 0, 0, 1, 0},
    {567, 1, 11, 3, 0, 0, 0, 0, 1, 1}, {574, 1, 14, 3, 0, 0, 0, 0, 2, 1}, {618, 1, 17, 5, 0, 0, 0, 0, 3, 1}, {649, 1, 22, 3, 0, 0, 0, 0, 4, 1},
    {720, 1, 25, 5, 0, 0, 0, 0, 5, 1}};
static const CatalogProperty protocol_catalog_nav_properties[] = {{0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {6, catalog_kind_array, 1, 0, 0, 1},
    {13, catalog_kind_dynamic_string_list, 0, 0, 0, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {43, catalog_kind_dynamic_string, 1, 0, 0, 0}, {541, catalog_kind_enum, 0, 0, 59, 1}, {0, catalog_kind_string, 1, 0, 0, 2},
    {546, catalog_kind_dynamic_string, 0, 0, 0, 3}, {552, catalog_kind_action, 0, 0, 0, 4}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7},
    {0, catalog_kind_dynamic_string, 0, 0, 0, 0}, {605, catalog_kind_enum, 0, 59, 2, 1}, {613, catalog_kind_dynamic_boolean, 0, 0, 0, 2},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {639, catalog_kind_enum, 0, 61, 2, 0},
    {19, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {660, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {688, catalog_kind_enum, 0, 63, 2, 1}, {713, catalog_kind_enum, 0, 65, 3, 2}, {19, catalog_kind_child_list, 1, 0, 0, 255},
    {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_string, 1, 0, 0, 0}, {732, catalog_kind_boolean, 0, 0, 0, 1}};
static const CatalogFunction protocol_catalog_nav_functions[] = {{740, catalog_kind_void, 5, 30, 2}, {749, catalog_kind_void, 5, 32, 0}};
static const CatalogLocation protocol_catalog_nav_locations[] = {{19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1},
    {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3}, {19, catalog_kind_child_list, 1}, {19, catalog_kind_child_list, 3}};
static const uint16_t protocol_catalog_nav_size_hints[] = {0, 0, 0, 0, 0, 48, 80, 0, 256, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_nav_defaults[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    727};
static const uint16_t protocol_catalog_nav_type_metadata[] = {0, 0, 755, 800, 844, 0, 0};
static const char protocol_catalog_nav_strings[] =
    "route" "\000"
    "routes" "\000"
    "stack" "\000"
    "children" "\000"
    "weight" "\000"
    "NavHost" "\000"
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
    "icon" "\000"
    "badge" "\000"
    "action" "\000"
    "NavItem" "\000"
    "NavBar" "\000"
    "NavigationRail" "\000"
    "permanent" "\000"
    "modal" "\000"
    "variant" "\000"
    "open" "\000"
    "Drawer" "\000"
    "slash" "\000"
    "chevron" "\000"
    "separator" "\000"
    "Breadcrumb" "\000"
    "current" "\000"
    "horizontal" "\000"
    "vertical" "\000"
    "direction" "\000"
    "process" "\000"
    "finish" "\000"
    "status" "\000"
    "Steps" "\000"
    "false" "\000"
    "replace" "\000"
    "navigate" "\000"
    "back" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"height\":48}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":80}}}" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":256}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_nav = {"io.github.simplesoftwareorg.jui.nav.v1", "1.0", protocol_catalog_nav_strings,
    protocol_catalog_nav_names, protocol_catalog_nav_types, protocol_catalog_nav_properties, protocol_catalog_nav_functions, 7, 2, 4,
    protocol_catalog_nav_locations, 0xfe6bd19281498684u, NULL, protocol_catalog_nav_size_hints, protocol_catalog_nav_defaults,
    protocol_catalog_nav_type_metadata, NULL, 0};

#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_display_names[] = {54, 68, 72, 82, 95, 106, 120, 125, 132, 138, 144, 151, 160, 165, 171, 177, 189, 198, 210,
    217, 222, 227, 232, 243, 248, 257, 262, 267, 276, 286, 303, 317, 323, 331, 338, 344, 350, 355, 361, 369, 376, 383, 388, 397, 403, 416, 425, 438,
    443, 452, 460, 465, 472, 483, 497, 508, 519, 529, 538, 569, 575, 626, 634, 538, 171, 675, 677, 679, 681, 723, 731, 737, 742, 747};
static const CatalogType protocol_catalog_display_types[] = {{39, 1, 0, 5, 0, 0, 0, 0, 0, 1}, {560, 1, 5, 6, 0, 0, 0, 0, 1, 1},
    {606, 1, 11, 5, 0, 0, 0, 0, 2, 1}, {656, 1, 16, 5, 0, 0, 0, 0, 3, 1}, {694, 1, 21, 5, 0, 0, 0, 0, 4, 0}, {761, 1, 26, 5, 0, 0, 0, 0, 4, 0}};
static const CatalogProperty protocol_catalog_display_properties[] = {{0, catalog_kind_dynamic_string, 0, 0, 0, 0},
    {10, catalog_kind_boolean, 0, 0, 0, 1}, {16, catalog_kind_action, 0, 0, 0, 2}, {23, catalog_kind_child_list, 1, 0, 0, 255},
    {32, catalog_kind_number, 0, 0, 0, 7}, {44, catalog_kind_dynamic_string, 1, 0, 0, 0}, {50, catalog_kind_string, 1, 0, 0, 1},
    {546, catalog_kind_enum, 0, 0, 59, 2}, {551, catalog_kind_dynamic_boolean, 0, 0, 0, 3}, {23, catalog_kind_child_list, 0, 0, 0, 255},
    {32, catalog_kind_number, 0, 0, 0, 7}, {585, catalog_kind_enum, 0, 59, 2, 0}, {590, catalog_kind_boolean, 0, 0, 0, 1},
    {598, catalog_kind_boolean, 0, 0, 0, 2}, {23, catalog_kind_child_list, 1, 0, 0, 255}, {32, catalog_kind_number, 0, 0, 0, 7},
    {615, catalog_kind_dynamic_string, 0, 0, 0, 0}, {620, catalog_kind_dynamic_string, 1, 0, 0, 1}, {642, catalog_kind_enum, 0, 61, 4, 2},
    {650, catalog_kind_component_id, 0, 0, 0, 255}, {32, catalog_kind_number, 0, 0, 0, 7}, {669, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {683, catalog_kind_enum, 0, 65, 4, 1}, {689, catalog_kind_number, 0, 0, 0, 2}, {44, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {32, catalog_kind_number, 0, 0, 0, 7}, {701, catalog_kind_dynamic_string, 1, 0, 0, 0}, {705, catalog_kind_dynamic_string, 0, 0, 0, 1},
    {717, catalog_kind_dynamic_number, 0, 0, 0, 2}, {757, catalog_kind_enum, 0, 69, 5, 3}, {32, catalog_kind_number, 0, 0, 0, 7}};
static const CatalogLocation protocol_catalog_display_locations[] = {{23, catalog_kind_child_list, 3}, {23, catalog_kind_child_list, 4},
    {23, catalog_kind_child_list, 3}, {650, catalog_kind_component_id, 3}};
static const uint16_t protocol_catalog_display_size_hints[] = {0, 0, 0, 0, 0, 0, 0, 0, 160, 160, 0, 0};
static const uint16_t protocol_catalog_display_type_metadata[] = {0, 0, 0, 0, 770, 0};
static const CatalogBound protocol_catalog_display_bounds[] = {{23, 1, 21.0, 0.0}};
static const char protocol_catalog_display_strings[] =
    "selection" "\000"
    "lines" "\000"
    "action" "\000"
    "children" "\000"
    "weight" "\000"
    "Tree" "\000"
    "label" "\000"
    "key" "\000"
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
    "expanded" "\000"
    "TreeItem" "\000"
    "start" "\000"
    "alternate" "\000"
    "mode" "\000"
    "pending" "\000"
    "reverse" "\000"
    "Timeline" "\000"
    "time" "\000"
    "title" "\000"
    "default" "\000"
    "success" "\000"
    "variant" "\000"
    "child" "\000"
    "TimelineItem" "\000"
    "value" "\000"
    "L" "\000"
    "M" "\000"
    "Q" "\000"
    "H" "\000"
    "level" "\000"
    "size" "\000"
    "QRCode" "\000"
    "url" "\000"
    "description" "\000"
    "ratio" "\000"
    "contain" "\000"
    "cover" "\000"
    "fill" "\000"
    "none" "\000"
    "scaleDown" "\000"
    "fit" "\000"
    "Picture" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":160,\"height\":160}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_display = {"io.github.simplesoftwareorg.jui.display.v1", "1.0", protocol_catalog_display_strings,
    protocol_catalog_display_names, protocol_catalog_display_types, protocol_catalog_display_properties, NULL, 6, 0, 4,
    protocol_catalog_display_locations, 0xbcea7e9162a8d9b9u, NULL, protocol_catalog_display_size_hints, NULL, protocol_catalog_display_type_metadata,
    protocol_catalog_display_bounds, 1};

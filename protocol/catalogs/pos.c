#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_pos_names[] = {77, 91, 95, 105, 118, 129, 143, 148, 155, 161, 167, 174, 183, 188, 194, 200, 212, 221, 233,
    240, 245, 250, 255, 266, 271, 280, 285, 290, 299, 309, 326, 340, 346, 354, 361, 367, 373, 378, 384, 392, 399, 406, 411, 420, 426, 439, 448, 461,
    466, 475, 483, 488, 495, 506, 520, 531, 542, 552, 561};
static const CatalogType protocol_catalog_pos_types[] = {{35, 1, 0, 6, 0, 0, 0, 0, 0, 0}, {59, 1, 6, 3, 0, 0, 0, 0, 0, 1},
    {589, 1, 9, 7, 0, 0, 0, 0, 1, 0}, {619, 1, 16, 7, 0, 0, 0, 0, 1, 0}};
static const CatalogProperty protocol_catalog_pos_properties[] = {{0, catalog_kind_dynamic_number, 1, 0, 0, 0},
    {6, catalog_kind_dynamic_string_list, 1, 0, 0, 1}, {11, catalog_kind_number, 0, 0, 0, 2}, {15, catalog_kind_action, 0, 0, 0, 3},
    {22, catalog_kind_dynamic_string, 0, 0, 0, 4}, {28, catalog_kind_number, 0, 0, 0, 7}, {42, catalog_kind_number, 0, 0, 0, 0},
    {50, catalog_kind_child_list, 1, 0, 0, 255}, {28, catalog_kind_number, 0, 0, 0, 7}, {22, catalog_kind_dynamic_string, 1, 0, 0, 0},
    {71, catalog_kind_dynamic_string, 0, 0, 0, 1}, {569, catalog_kind_enum, 0, 0, 59, 2}, {574, catalog_kind_dynamic_string, 0, 0, 0, 3},
    {580, catalog_kind_dynamic_boolean, 0, 0, 0, 4}, {15, catalog_kind_action, 1, 0, 0, 5}, {28, catalog_kind_number, 0, 0, 0, 7},
    {22, catalog_kind_dynamic_string, 1, 0, 0, 0}, {601, catalog_kind_dynamic_number, 1, 0, 0, 1}, {71, catalog_kind_dynamic_string, 0, 0, 0, 2},
    {610, catalog_kind_dynamic_string, 0, 0, 0, 3}, {615, catalog_kind_number, 0, 0, 0, 4}, {15, catalog_kind_action, 0, 0, 0, 5},
    {28, catalog_kind_number, 0, 0, 0, 7}, {0, catalog_kind_dynamic_number, 1, 0, 0, 0}, {628, catalog_kind_dynamic_string, 1, 0, 0, 1},
    {637, catalog_kind_dynamic_number, 0, 0, 0, 2}, {646, catalog_kind_dynamic_boolean, 0, 0, 0, 3}};
static const CatalogFunction protocol_catalog_pos_functions[] = {{655, catalog_kind_string, 5, 23, 4}};
static const CatalogLocation protocol_catalog_pos_locations[] = {{50, catalog_kind_child_list, 1}};
static const uint16_t protocol_catalog_pos_size_hints[] = {0, 312, 0, 0, 0, 0, 0, 0};
static const uint16_t protocol_catalog_pos_type_metadata[] = {673, 0, 0, 0};
static const CatalogBound protocol_catalog_pos_bounds[] = {{2, 1, 0.0, 0.0}, {6, 1, 1.0, 0.0}, {20, 1, 0.0, 0.0}};
static const char protocol_catalog_pos_strings[] =
    "value" "\000"
    "keys" "\000"
    "max" "\000"
    "action" "\000"
    "label" "\000"
    "weight" "\000"
    "Keypad" "\000"
    "columns" "\000"
    "children" "\000"
    "ProductGrid" "\000"
    "price" "\000"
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
    "disabled" "\000"
    "ProductTile" "\000"
    "quantity" "\000"
    "note" "\000"
    "min" "\000"
    "CartLine" "\000"
    "currency" "\000"
    "decimals" "\000"
    "grouping" "\000"
    "formatMinorUnits" "\000"
    "{\"extensions\":{\"juiSizeHint\":{\"width\":0,\"height\":312}}}" "\000"
    "";
const ProtocolCatalog protocol_catalog_pos = {"io.github.simplesoftwareorg.jui.pos.v1", "1.0", protocol_catalog_pos_strings,
    protocol_catalog_pos_names, protocol_catalog_pos_types, protocol_catalog_pos_properties, protocol_catalog_pos_functions, 4, 1, 4,
    protocol_catalog_pos_locations, 0xd1d11d52ee999622u, NULL, protocol_catalog_pos_size_hints, NULL, protocol_catalog_pos_type_metadata,
    protocol_catalog_pos_bounds, 3};

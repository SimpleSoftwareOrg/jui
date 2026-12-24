#include <stddef.h>

#include "protocol/catalogs/catalogs.h"

static const uint16_t protocol_catalog_track_names[] = {18, 31, 44, 52};
static const CatalogType protocol_catalog_track_types[] = {{101, 1, 0, 10, 0, 0, 0, 0, 0, 0}, {138, 1, 10, 9, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty protocol_catalog_track_properties[] = {{0, catalog_kind_any, 1, 0, 0, 0}, {5, catalog_kind_any, 1, 0, 0, 1},
    {10, catalog_kind_dynamic_number, 1, 0, 0, 2}, {15, catalog_kind_dynamic_number, 1, 0, 0, 3}, {62, catalog_kind_enum, 0, 0, 4, 4},
    {67, catalog_kind_dynamic_number, 0, 0, 0, 5}, {71, catalog_kind_dynamic_string, 0, 0, 0, 6}, {81, catalog_kind_dynamic_string, 1, 0, 0, 8},
    {87, catalog_kind_action, 0, 0, 0, 9}, {94, catalog_kind_number, 0, 0, 0, 7}, {107, catalog_kind_any, 1, 0, 0, 0},
    {0, catalog_kind_any, 1, 0, 0, 1}, {113, catalog_kind_any, 1, 0, 0, 2}, {119, catalog_kind_any, 0, 0, 0, 3},
    {71, catalog_kind_dynamic_string, 0, 0, 0, 4}, {81, catalog_kind_dynamic_string, 1, 0, 0, 5}, {87, catalog_kind_action, 0, 0, 0, 6},
    {125, catalog_kind_action, 0, 0, 0, 8}, {94, catalog_kind_number, 0, 0, 0, 7}};
static const char protocol_catalog_track_strings[] =
    "rows" "\000"
    "bars" "\000"
    "from" "\000"
    "to" "\000"
    "microseconds" "\000"
    "milliseconds" "\000"
    "minutes" "\000"
    "timeOfDay" "\000"
    "unit" "\000"
    "now" "\000"
    "selection" "\000"
    "label" "\000"
    "action" "\000"
    "weight" "\000"
    "Spans" "\000"
    "steps" "\000"
    "marks" "\000"
    "links" "\000"
    "toggleAction" "\000"
    "StepMap" "\000"
    "";
const ProtocolCatalog protocol_catalog_track = {"io.github.simplesoftwareorg.jui.track.v1", "1.0", protocol_catalog_track_strings,
    protocol_catalog_track_names, protocol_catalog_track_types, protocol_catalog_track_properties, NULL, 2, 0, 6, NULL, 0x63fb23993279d14eu, NULL,
    NULL, NULL, NULL, NULL, 0};

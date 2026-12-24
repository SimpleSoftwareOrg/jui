#include "catalog.h"
#include "spans.h"
#include "step_map.h"
#include "packages/track/track.h"

static const SdkComponent track_components[track_kind_count] = {
    [track_spans] = {track_spans_constrain, track_spans_measure, track_spans_paint, track_spans_event, track_spans_writes},
    [track_step_map] = {track_step_map_constrain, track_step_map_measure, track_step_map_paint, track_step_map_event, track_step_map_writes},
};

const SdkPackage track_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = track_catalog_hash, .component_count = track_kind_count, .components = track_components};

const SdkPackage *track_package(void) {
    return &track_descriptor;
}

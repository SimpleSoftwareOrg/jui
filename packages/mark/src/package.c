#include "catalog.h"
#include "compare.h"
#include "mark_layer.h"
#include "packages/mark/mark.h"

static const SdkComponent mark_components[mark_kind_count] = {
    [mark_mark_layer] = {mark_mark_layer_constrain, mark_mark_layer_measure, mark_mark_layer_paint, mark_mark_layer_event, mark_mark_layer_writes},
    [mark_compare] = {mark_compare_constrain, mark_compare_measure, mark_compare_paint, mark_compare_event, mark_compare_writes},
};

const SdkPackage mark_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = mark_catalog_hash, .component_count = mark_kind_count, .components = mark_components};

const SdkPackage *mark_package(void) {
    return &mark_descriptor;
}

#include "parts.h"

static const SdkComponent dock_components[dock_kind_count] = {
    [dock_dock] = {dock_constrain, dock_measure, dock_paint, dock_event, 0},
    [dock_dock_mark] = {0, dock_mark_measure, dock_mark_paint, dock_mark_event, 0},
};

const SdkPackage dock_descriptor = {.abi_hash = sdk_abi_hash,
                                    .catalog_hash = dock_catalog_hash,
                                    .component_count = dock_kind_count,
                                    .components = dock_components};

const SdkPackage *dock_package(void) {
    return &dock_descriptor;
}

#include "parts.h"

static SdkSize mark_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return 0;
}

static void mark_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

static const SdkComponent dock_components[dock_kind_count] = {
    [dock_dock] = {dock_constrain, dock_measure, dock_paint, dock_event, 0},
    [dock_dock_mark] = {0, mark_measure, mark_paint, 0, 0},
};

const SdkPackage dock_descriptor = {.abi_hash = sdk_abi_hash,
                                    .catalog_hash = dock_catalog_hash,
                                    .component_count = dock_kind_count,
                                    .components = dock_components};

const SdkPackage *dock_package(void) {
    return &dock_descriptor;
}

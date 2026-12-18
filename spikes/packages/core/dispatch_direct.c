#include "bounds.h"
#include "core.h"
#include "dispatch.h"
#include "sdk_abi.h"

enum {
    component_cap = 64
};

static const SdkPackage *registered[core_slot_cap];

uint32_t dispatch_loaded(uint32_t slot) {
    return slot < core_slot_cap && registered[slot] != 0;
}

static uint32_t components_valid(uint32_t slot, const SdkPackage *package) {
    uint32_t count = package->component_count;
    if (count == 0 || count > component_cap) {
        return 0;
    }
    if (!bounds_package(slot, (uintptr_t)package->components, count * (uint32_t)sizeof(SdkComponent))) {
        return 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        const SdkComponent *component = &package->components[i];
        if (!bounds_function(slot, (uintptr_t)component->measure) || !bounds_function(slot, (uintptr_t)component->paint)) {
            return 0;
        }
    }
    return 1;
}

uint32_t core_register(uint32_t slot, const SdkPackage *package) {
    if (slot >= core_slot_cap) {
        return core_register_slot;
    }
    if (!bounds_package(slot, (uintptr_t)package, (uint32_t)sizeof *package)) {
        return core_register_bounds;
    }
    if (package->abi_hash != sdk_abi_hash) {
        return core_register_abi;
    }
    if (package->catalog_hash != core_catalog_hash(slot)) {
        return core_register_catalog;
    }
    if (!components_valid(slot, package)) {
        return core_register_shape;
    }
    registered[slot] = package;
    return core_register_ok;
}

static const SdkComponent *component_of(SdkNode node) {
    uint32_t slot = core_node_slot(node);
    if (!dispatch_loaded(slot) || core_node_type(node) >= registered[slot]->component_count) {
        return 0;
    }
    return &registered[slot]->components[core_node_type(node)];
}

static void measure_slot(uint32_t slot, uint32_t first, uint32_t end) {
    for (SdkNode node = first; node < end; node++) {
        const SdkComponent *component = core_node_slot(node) == slot ? component_of(node) : 0;
        if (component != 0) {
            core_node_set_size(node, component->measure(node));
            core_count_call();
        }
    }
}

static void paint_slot(uint32_t slot, uint32_t first, uint32_t end) {
    for (SdkNode node = first; node < end; node++) {
        const SdkComponent *component = core_node_slot(node) == slot ? component_of(node) : 0;
        if (component != 0 && core_node_placed(node)) {
            component->paint(node, core_node_point(node), core_node_size(node));
            core_count_call();
        }
    }
}

void dispatch_measure(uint32_t first, uint32_t end) {
    for (uint32_t slot = 0; slot < core_slot_cap; slot++) {
        if (dispatch_loaded(slot)) {
            measure_slot(slot, first, end);
        }
    }
}

void dispatch_paint(uint32_t first, uint32_t end) {
    for (uint32_t slot = 0; slot < core_slot_cap; slot++) {
        if (dispatch_loaded(slot)) {
            paint_slot(slot, first, end);
        }
    }
}

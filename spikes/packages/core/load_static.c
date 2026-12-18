#include "basic.h"
#include "chart.h"
#include "core.h"

uint32_t core_load_static(uint32_t slot) {
    if (slot == core_package_basic) {
        return core_register(slot, basic_package());
    }
    if (slot == core_package_chart) {
        return core_register(slot, chart_package());
    }
    return core_register_slot;
}

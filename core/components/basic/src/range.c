#include "parts.h"

enum { keyboard_parts = 100, range_limit = 536870912, scale_limit = 65535 };

static int32_t bounded(int32_t value) {
    int32_t low = value < -range_limit ? -range_limit : value;
    return low > range_limit ? range_limit : low;
}

uint32_t basic_ratio(uint32_t part, uint32_t whole, uint32_t length) {
    uint32_t shift = 0;
    while (whole > scale_limit || length > scale_limit) {
        if (whole > scale_limit) {
            part >>= 1;
            whole >>= 1;
        } else {
            length >>= 1;
            shift++;
        }
    }
    return whole > 0 ? (part * length / whole) << shift : 0;
}

void basic_slider_range(SdkNode node, BasicRange *range) {
    *range = (BasicRange){bounded(sdk_number(node, jui_basic_slider_min)), bounded(sdk_number(node, jui_basic_slider_max)), 1};
    int32_t steps = sdk_number(node, jui_basic_slider_steps);
    int32_t span = range->high > range->low ? range->high - range->low : 0;
    range->high = range->low + span;
    range->step = steps > 0 && span / steps > 0 ? span / steps : 1;
    range->step = steps <= 0 && span / keyboard_parts > 1 ? span / keyboard_parts : range->step;
}

int32_t basic_slider_snapped(SdkNode node, const BasicRange *range, int32_t value) {
    int32_t clamped = value < range->low ? range->low : value;
    clamped = clamped > range->high ? range->high : clamped;
    if (sdk_number(node, jui_basic_slider_steps) <= 0) {
        return clamped;
    }
    int32_t offset = clamped - range->low;
    int32_t steps = (offset + range->step / basic_halves) / range->step;
    int32_t result = range->low + steps * range->step;
    return result > range->high ? result - range->step : result;
}

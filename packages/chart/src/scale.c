#include "parts.h"
#include "rt/conv.h"

static const uint8_t nice_steps[] = {1, 2, 5, 10};
static const int64_t sum_limit = 1152921504606846976;

int64_t chart_sum(int64_t total, int64_t value) {
    int64_t sum = total + value;
    return sum > sum_limit ? sum_limit : (sum < -sum_limit ? -sum_limit : sum);
}

static int64_t step_of(uint64_t span) {
    uint64_t raw = span / chart_ticks;
    uint64_t magnitude = 1;
    while (magnitude <= raw / chart_base) {
        magnitude *= chart_base;
    }
    for (uint32_t index = 0; index < sizeof nice_steps / sizeof nice_steps[0]; index++) {
        uint64_t step = nice_steps[index] * magnitude;
        if (step * chart_ticks >= span) {
            return (int64_t)step;
        }
    }
    return (int64_t)(magnitude * chart_base);
}

static int64_t floored(int64_t value, int64_t step) {
    int64_t whole = value / step * step;
    return whole > value ? whole - step : whole;
}

ChartScale chart_scale_of(int64_t lowest, int64_t highest) {
    int64_t low = lowest < highest ? lowest : highest;
    int64_t high = lowest < highest ? highest : lowest;
    int64_t step = step_of((uint64_t)(high - low));
    ChartScale scale = {floored(low, step), floored(high, step), step};
    scale.high += scale.high < high || scale.high == scale.low ? step : 0;
    return scale;
}

uint32_t chart_tick_count(const ChartScale *scale, uint32_t limit) {
    uint32_t steps = conv_low_u32((uint64_t)((scale->high - scale->low) / scale->step));
    return chart_less(steps + 1, limit);
}

int64_t chart_tick(const ChartScale *scale, uint32_t index) {
    return scale->low + index * scale->step;
}

uint32_t chart_ratio(int64_t part, int64_t whole, uint32_t most, uint32_t scale) {
    while (whole > most) {
        part >>= 1;
        whole >>= 1;
    }
    return conv_low_u32((uint64_t)(part * scale / (whole > 0 ? whole : 1)));
}

uint32_t chart_offset(const ChartScale *scale, int64_t value, uint32_t extent) {
    int64_t inside = value < scale->low ? scale->low : (value > scale->high ? scale->high : value);
    return chart_ratio(scale->high - inside, scale->high - scale->low, sdk_pack_mask, chart_less(extent, sdk_pack_mask));
}

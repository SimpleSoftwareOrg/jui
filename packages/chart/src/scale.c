#include "parts.h"

static const int32_t nice_steps[] = {1, 2, 5, 10};

int32_t chart_bounded(int32_t value) {
    return value > chart_value_limit ? chart_value_limit : (value < -chart_value_limit ? -chart_value_limit : value);
}

static int32_t step_of(uint32_t span) {
    uint32_t raw = chart_more(span / chart_ticks, 1);
    uint32_t magnitude = 1;
    while (magnitude <= raw / chart_base) {
        magnitude *= chart_base;
    }
    for (uint32_t index = 0; index < sizeof nice_steps / sizeof nice_steps[0]; index++) {
        uint32_t step = (uint32_t)nice_steps[index] * magnitude;
        if (step * chart_ticks >= span) {
            return (int32_t)step;
        }
    }
    return (int32_t)(magnitude * chart_base);
}

static int32_t floored(int32_t value, int32_t step) {
    int32_t whole = value / step * step;
    return whole > value ? whole - step : whole;
}

ChartScale chart_scale_of(int32_t lowest, int32_t highest) {
    int32_t low = chart_bounded(lowest < highest ? lowest : highest);
    int32_t high = chart_bounded(lowest < highest ? highest : lowest);
    int32_t step = step_of((uint32_t)high - (uint32_t)low);
    ChartScale scale = {floored(low, step), floored(high, step), step};
    scale.high += scale.high < high || scale.high == scale.low ? step : 0;
    return scale;
}

uint32_t chart_tick_count(const ChartScale *scale, uint32_t limit) {
    return chart_less(((uint32_t)scale->high - (uint32_t)scale->low) / (uint32_t)chart_more((uint32_t)scale->step, 1) + 1, limit);
}

int32_t chart_tick(const ChartScale *scale, uint32_t index) {
    return (int32_t)((uint32_t)scale->low + index * (uint32_t)scale->step);
}

uint32_t chart_offset(const ChartScale *scale, int32_t value, uint32_t extent) {
    int32_t inside = value < scale->low ? scale->low : (value > scale->high ? scale->high : value);
    uint32_t span = (uint32_t)scale->high - (uint32_t)scale->low;
    uint32_t distance = (uint32_t)scale->high - (uint32_t)inside;
    uint32_t shift = 0;
    while ((span >> shift) > sdk_pack_mask && shift < chart_shift_limit) {
        shift++;
    }
    uint32_t reduced = chart_more(span >> shift, 1);
    return (distance >> shift) * chart_less(extent, sdk_pack_mask) / reduced;
}

#include "core/scroll/scroll.h"

enum {
    fraction_bits = 30,
    word_top = 63,
    root_top = 62,
    halves = 2,
    bezier_weight = 3,
    half_milli = 500,
    spline_samples = 100,
    bisection_cap = 64,
    spline_precision = 100000,
    per_mille = 1000,
    per_hundred = 100,
    inflexion = 350,
    start_tension = 500,
    end_tension = 1000,
    friction_per_million = 15000,
    gravity_micro = 9806650,
    inches_per_metre_centi = 3937,
    density_ppi = 160,
    tuning = 840,
    decay_slow_percent = 78,
    decay_fast_percent = 90,
    us_per_second = 1000000,
    milli_per_unit = 1000
};

static const int64_t one = (int64_t)1 << fraction_bits;

static int64_t product(int64_t first, int64_t second) {
    return first * second / one;
}

static int64_t top_bit(uint64_t value) {
    int64_t bit = 0;
    for (int64_t place = word_top; place > 0 && bit == 0; place--) {
        bit = (value >> place) != 0 ? place : 0;
    }
    return bit;
}

static int64_t log2_fixed(uint64_t value) {
    int64_t whole = top_bit(value) - fraction_bits;
    uint64_t mantissa = whole >= 0 ? value >> whole : value << -whole;
    int64_t result = whole * one;
    for (int64_t bit = fraction_bits; bit > 0; bit--) {
        mantissa = mantissa * mantissa >> fraction_bits;
        if (mantissa >= (uint64_t)(halves * one)) {
            mantissa >>= 1;
            result += (int64_t)1 << (bit - 1);
        }
    }
    return result;
}

__attribute__((noinline)) uint64_t jui_square_root(uint64_t value) {
    uint64_t result = 0;
    for (uint64_t bit = (uint64_t)1 << root_top; bit > 0; bit >>= halves) {
        bool fits = value >= result + bit;
        value -= fits ? result + bit : 0;
        result = fits ? (result >> 1) + bit : result >> 1;
    }
    return result;
}

static uint64_t exp2_fixed(int64_t power) {
    int64_t whole = power / one - (power % one < 0 ? 1 : 0);
    uint64_t part = (uint64_t)(power - whole * one);
    uint64_t result = (uint64_t)one;
    uint64_t root = (uint64_t)(halves * one);
    for (int64_t bit = fraction_bits; bit > 0; bit--) {
        root = jui_square_root(root << fraction_bits);
        result = ((part >> (bit - 1)) & 1) != 0 ? result * root >> fraction_bits : result;
    }
    return whole >= 0 ? result << whole : result >> -whole;
}

static int64_t percent_log(int64_t percent) {
    return log2_fixed((uint64_t)(percent * one / per_hundred));
}

static int64_t duration_power(void) {
    int64_t slow = percent_log(decay_slow_percent);
    int64_t fast = percent_log(decay_fast_percent);
    return fast * one / (slow - fast);
}

static int64_t friction_force_milli(void) {
    int64_t force = (int64_t)gravity_micro * inches_per_metre_centi * density_ppi * tuning / per_mille;
    return force * friction_per_million / ((int64_t)per_hundred * us_per_second * us_per_second / per_mille);
}

JuiFling jui_fling_spline(uint32_t speed) {
    JuiFling fling = {0, 0};
    if (speed == 0) {
        return fling;
    }
    uint64_t ratio = (uint64_t)((int64_t)inflexion * speed * one / friction_force_milli());
    uint64_t seconds = exp2_fixed(product(duration_power(), log2_fixed(ratio)));
    fling.duration = seconds * us_per_second >> fraction_bits;
    fling.distance = (uint64_t)inflexion * speed * fling.duration / us_per_second;
    return fling;
}

static int64_t bezier(int64_t middle, int64_t first, int64_t second) {
    int64_t rest = one - middle;
    int64_t weight = bezier_weight * product(middle, rest);
    int64_t cube = product(product(middle, middle), middle);
    return product(weight, product(rest, first) + product(middle, second)) + cube;
}

static int64_t spline_at(int64_t index) {
    int64_t alpha = index * one / spline_samples;
    int64_t first = (int64_t)start_tension * inflexion * one / per_mille / per_mille;
    int64_t second = one - (int64_t)end_tension * (per_mille - inflexion) * one / per_mille / per_mille;
    int64_t low = 0;
    int64_t high = one;
    int64_t middle = 0;
    bool close = index >= spline_samples;
    for (uint32_t step = 0; step < bisection_cap && !close; step++) {
        middle = low + (high - low) / halves;
        int64_t reached = bezier(middle, first, second);
        int64_t miss = reached > alpha ? reached - alpha : alpha - reached;
        low = reached > alpha ? low : middle;
        high = reached > alpha ? middle : high;
        close = miss < one / spline_precision;
    }
    return index < spline_samples ? bezier(middle, (int64_t)start_tension * one / per_mille, one) : one;
}

__attribute__((minsize)) uint64_t jui_fling_travel_milli(JuiFling fling, uint64_t elapsed) {
    if (fling.duration == 0 || elapsed >= fling.duration) {
        return fling.distance;
    }
    int64_t share = (int64_t)(elapsed * spline_samples * (uint64_t)one / fling.duration);
    int64_t index = share / one;
    int64_t low = spline_at(index);
    int64_t position = low + product(spline_at(index + 1) - low, share - index * one);
    return fling.distance * (uint64_t)position >> fraction_bits;
}

uint64_t jui_fling_travel(JuiFling fling, uint64_t elapsed) {
    return (jui_fling_travel_milli(fling, elapsed) + half_milli) / milli_per_unit;
}

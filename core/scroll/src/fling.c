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
    spline_first = 187904819,
    spline_second = 375809639,
    duration_exponent = 790561332,
    friction_milli = 778353,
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

__attribute__((minsize)) JuiFling jui_fling_spline(uint32_t speed) {
    JuiFling fling = {0, 0};
    if (speed == 0) {
        return fling;
    }
    uint64_t ratio = (uint64_t)((int64_t)inflexion * speed * one / friction_milli);
    uint64_t seconds = exp2_fixed(product(duration_exponent, log2_fixed(ratio)));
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

__attribute__((minsize)) static int64_t spline_at(int64_t index) {
    int64_t alpha = index * one / spline_samples;
    int64_t low = 0;
    int64_t high = one;
    int64_t middle = 0;
    bool close = index >= spline_samples;
    for (uint32_t step = 0; step < bisection_cap && !close; step++) {
        middle = low + (high - low) / halves;
        int64_t reached = bezier(middle, spline_first, spline_second);
        int64_t miss = reached > alpha ? reached - alpha : alpha - reached;
        low = reached > alpha ? low : middle;
        high = reached > alpha ? middle : high;
        close = miss < one / spline_precision;
    }
    return index < spline_samples ? bezier(middle, (int64_t)start_tension * one / per_mille, one) : one;
}

__attribute__((minsize)) uint64_t jui_fling_travel(JuiFling fling, uint64_t elapsed) {
    if (fling.duration == 0 || elapsed >= fling.duration) {
        return (fling.distance + half_milli) / milli_per_unit;
    }
    int64_t share = (int64_t)(elapsed * spline_samples * (uint64_t)one / fling.duration);
    int64_t index = share / one;
    int64_t low = spline_at(index);
    int64_t position = low + product(spline_at(index + 1) - low, share - index * one);
    uint64_t reached = fling.distance * (uint64_t)position >> fraction_bits;
    return (reached + half_milli) / milli_per_unit;
}

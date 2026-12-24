#include <string.h>

#include "internal.h"

enum { cosine_steps = 4, cube_root_steps = 3, root_one = 0, root_two = 1, root_three = 2 };

static const double root_three_half = 0.8660254037844386;
static const uint64_t cube_root_guess_bias = 0x2A9F7893782DA1CEull;
static const uint64_t cube_root_guess_divisor = 3;
static const double linear_dominance = 1e12;
static const double double_root_tolerance = 0.000000000001;
static const double one_third = 0.3333333333333333;
static const double one_ninth = 0.1111111111111111;
static const double one_fifty_fourth = 0.018518518518518517;
static const double one_sixth = 0.16666666666666666;
static const double factor_three = 3.0;
static const double factor_four = 4.0;
static const double factor_six = 6.0;
static const double factor_nine = 9.0;
static const double factor_twelve = 12.0;
static const double factor_twenty_seven = 27.0;
static const double factor_minus_half = -0.5;
static const double not_a_number = __builtin_nan("");
static const double rounding_shift = 6755399441055744.0;
static const float float_rounding_shift = 12582912.0f;
static const uint32_t float_rounding_bits = 0x4B400000u;
static const double float_whole_bound = 4194304.0;

double msdf_floor(double value) {
    double rounded = (value + rounding_shift) - rounding_shift;
    return rounded > value ? rounded - 1.0 : rounded;
}

double msdf_ceiling(double value) {
    return -msdf_floor(-value);
}

int32_t msdf_whole(double value) {
    double bounded = value < -float_whole_bound ? -float_whole_bound : (value > float_whole_bound ? float_whole_bound : value);
    float shifted = (float)msdf_floor(bounded) + float_rounding_shift;
    uint32_t bits = 0;
    memcpy(&bits, &shifted, sizeof bits);
    return (int32_t)(bits - float_rounding_bits);
}

double msdf_cube_root(double value) {
    if (!(value > 0.0)) {
        return value;
    }
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    bits = bits / cube_root_guess_divisor + cube_root_guess_bias;
    double root = 0.0;
    memcpy(&root, &bits, sizeof root);
    for (int32_t step = 0; step < cube_root_steps; step++) {
        double cube = root * root * root;
        root = root * (cube + unit_twice * value) / (unit_twice * cube + value);
    }
    return root;
}

void msdf_solve_quadratic(double square_factor, double linear_factor, double constant, double roots[quadratic_roots]) {
    roots[root_two] = not_a_number;
    if (square_factor == 0.0 || __builtin_fabs(linear_factor) > linear_dominance * __builtin_fabs(square_factor)) {
        roots[root_one] = -constant / linear_factor;
        return;
    }
    double half = unit_half * linear_factor;
    double discriminant = half * half - square_factor * constant;
    if (discriminant == 0.0) {
        roots[root_one] = -half / square_factor;
        return;
    }
    roots[root_one] = (-half - __builtin_elementwise_sqrt(discriminant)) / square_factor;
    roots[root_two] = (-half + __builtin_elementwise_sqrt(discriminant)) / square_factor;
}

static double cosine_above_half(double gap) {
    double excess = __builtin_elementwise_sqrt(gap * one_sixth);
    for (int32_t step = 0; step < cosine_steps && excess > 0.0; step++) {
        double value = excess * excess * (factor_four * excess + factor_six) - gap;
        excess -= value / (factor_twelve * excess * (1.0 + excess));
    }
    return excess;
}

static void three_real_roots(double depressed, double resolvent, double shift, double roots[cubic_roots]) {
    double size = __builtin_elementwise_sqrt(depressed);
    double gap = 1.0 - __builtin_fabs(resolvent) / (depressed * size);
    double excess = cosine_above_half(gap > 0.0 ? gap : 0.0);
    double cosine = unit_half + excess;
    double sine = __builtin_elementwise_sqrt((unit_half - excess) * (1.0 + cosine));
    double magnitude = (resolvent < 0.0 ? -unit_twice : unit_twice) * size;
    roots[root_one] = magnitude * cosine - shift;
    roots[root_two] = magnitude * (factor_minus_half * cosine - root_three_half * sine) - shift;
    roots[root_three] = magnitude * (factor_minus_half * cosine + root_three_half * sine) - shift;
}

static void one_real_root(double depressed, double resolvent, double shift, double roots[cubic_roots]) {
    double radical = __builtin_elementwise_sqrt(resolvent * resolvent - depressed * depressed * depressed);
    double upper = (resolvent < 0.0 ? 1.0 : -1.0) * msdf_cube_root(__builtin_fabs(resolvent) + radical);
    double lower = upper == 0.0 ? 0.0 : depressed / upper;
    roots[root_one] = (upper + lower) - shift;
    roots[root_two] = not_a_number;
    roots[root_three] = not_a_number;
    if (upper == lower || __builtin_fabs(upper - lower) < double_root_tolerance * __builtin_fabs(upper + lower)) {
        roots[root_two] = factor_minus_half * (upper + lower) - shift;
    }
}

void msdf_solve_cubic(const double factors[cubic_roots], double roots[cubic_roots]) {
    double square = factors[root_one] * factors[root_one];
    double depressed = one_ninth * (square - factor_three * factors[root_two]);
    double inner = factors[root_one] * (unit_twice * square - factor_nine * factors[root_two]) + factor_twenty_seven * factors[root_three];
    double resolvent = one_fifty_fourth * inner;
    double shift = factors[root_one] * one_third;
    if (resolvent * resolvent < depressed * depressed * depressed) {
        three_real_roots(depressed, resolvent, shift, roots);
        return;
    }
    one_real_root(depressed, resolvent, shift, roots);
}

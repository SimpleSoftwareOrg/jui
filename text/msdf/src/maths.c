#include <string.h>

#include "internal.h"

enum { arc_sine_term_count = 25, circle_term_count = 11, cube_root_steps = 3, root_one = 0, root_two = 1, root_three = 2 };

static const double half_turn = 3.141592653589793;
static const double quarter_turn = 1.5707963267948966;
static const double root_three_half = 0.8660254037844386;
static const uint64_t cube_root_guess_bias = 0x2A9F7893782DA1CEull;
static const uint64_t cube_root_guess_divisor = 3;
static const double linear_dominance = 1e12;
static const double double_root_tolerance = 0.000000000001;
static const double one_third = 0.3333333333333333;
static const double one_ninth = 0.1111111111111111;
static const double one_fifty_fourth = 0.018518518518518517;
static const double factor_three = 3.0;
static const double factor_nine = 9.0;
static const double factor_twenty_seven = 27.0;
static const double factor_minus_two = -2.0;
static const double factor_minus_half = -0.5;
static const double not_a_number = __builtin_nan("");
static const double rounding_shift = 6755399441055744.0;
static const float float_rounding_shift = 12582912.0f;
static const uint32_t float_rounding_bits = 0x4B400000u;
static const double float_whole_bound = 4194304.0;

static const double arc_sine_terms[arc_sine_term_count] = {
    1.0, 0.16666666666666666, 0.075, 0.044642857142857144, 0.030381944444444444, 0.022372159090909092,
    0.017352764423076924, 0.01396484375, 0.011551800896139705, 0.009761609529194078, 0.008390335809616815,
    0.0073125258735988454, 0.006447210311889649, 0.005740037670841924, 0.005153309682319905, 0.004660143486915096,
    0.004240907093679363, 0.003880964558837669, 0.0035692053938259347, 0.003297059503473485, 0.0030578216492580306,
    0.002846178401108942, 0.00265787063820729, 0.0024894486782468836, 0.002338091892111975,
};

static const double cosine_terms[circle_term_count] = {
    1.0, -0.5, 0.041666666666666664, -0.001388888888888889, 0.0000248015873015873, -0.0000002755731922398589,
    0.00000000208767569878681, -0.000000000011470745597729725, 0.00000000000004779477332387385,
    -0.00000000000000015619206968586225, 0.0000000000000000004110317623312165,
};

static const double sine_terms[circle_term_count] = {
    1.0, -0.16666666666666666, 0.008333333333333333, -0.0001984126984126984, 0.0000027557319223985893,
    -0.00000002505210838544172, 0.00000000016059043836821613, -0.0000000000007647163731819816,
    0.0000000000000028114572543455206, -0.00000000000000000822063524662433, 0.000000000000000000019572941063391263,
};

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

static double polynomial(const double *terms, int32_t count, double variable) {
    int32_t index = count - 1;
    double sum = terms[index];
    while (index > 0) {
        index--;
        sum = sum * variable + terms[index];
    }
    return sum;
}

static double arc_sine_small(double value) {
    return value * polynomial(arc_sine_terms, arc_sine_term_count, value * value);
}

static double arc_cosine(double value) {
    if (value > unit_half) {
        return unit_twice * arc_sine_small(__builtin_elementwise_sqrt((1.0 - value) * unit_half));
    }
    if (value < -unit_half) {
        return half_turn - unit_twice * arc_sine_small(__builtin_elementwise_sqrt((1.0 + value) * unit_half));
    }
    return quarter_turn - arc_sine_small(value);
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

static void three_real_roots(double depressed, double resolvent, double shift, double roots[cubic_roots]) {
    double ratio = resolvent / __builtin_elementwise_sqrt(depressed * depressed * depressed);
    ratio = ratio < -1.0 ? -1.0 : (ratio > 1.0 ? 1.0 : ratio);
    double angle = arc_cosine(ratio) * one_third;
    double square = angle * angle;
    double cosine = polynomial(cosine_terms, circle_term_count, square);
    double sine = angle * polynomial(sine_terms, circle_term_count, square);
    double magnitude = factor_minus_two * __builtin_elementwise_sqrt(depressed);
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

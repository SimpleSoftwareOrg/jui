#include "msdf_internal.h"

enum { arc_sine_term_count = 25, circle_term_count = 11, cube_root_steps = 3 };

static const double half_turn = 3.141592653589793;
static const double quarter_turn = 1.5707963267948966;
static const double root_three_half = 0.8660254037844386;
static const unsigned long long cube_root_guess_bias = 0x2A9F7893782DA1CEull;

static const double arc_sine_terms[arc_sine_term_count] = {
    1.0, 0.16666666666666666, 0.075, 0.044642857142857144, 0.030381944444444444, 0.022372159090909092,
    0.017352764423076924, 0.01396484375, 0.011551800896139705, 0.009761609529194078, 0.008390335809616815,
    0.0073125258735988454, 0.006447210311889649, 0.005740037670841924, 0.005153309682319905, 0.004660143486915096,
    0.004240907093679363, 0.003880964558837669, 0.0035692053938259347, 0.003297059503473485, 0.0030578216492580306,
    0.002846178401108942, 0.00265787063820729, 0.0024894486782468836, 0.002338091892111975,
};

static const double cosine_terms[circle_term_count] = {
    1.0, -0.5, 0.041666666666666664, -0.001388888888888889, 0.0000248015873015873, -0.0000002755731922398589,
    0.00000000208767569878681, -0.000000000011470745597729725, 0.00000000000004779477332387385, -0.00000000000000015619206968586225,
    0.0000000000000000004110317623312165,
};

static const double sine_terms[circle_term_count] = {
    1.0, -0.16666666666666666, 0.008333333333333333, -0.0001984126984126984, 0.0000027557319223985893,
    -0.00000002505210838544172, 0.00000000016059043836821613, -0.0000000000007647163731819816, 0.0000000000000028114572543455206,
    -0.00000000000000000822063524662433, 0.000000000000000000019572941063391263,
};

static double polynomial(const double *terms, int count, double variable)
{
    double sum = terms[count - 1];
    int i;
    for (i = count - 2; i >= 0; i -= 1) {
        sum = sum * variable + terms[i];
    }
    return sum;
}

static double arc_sine_small(double value)
{
    return value * polynomial(arc_sine_terms, arc_sine_term_count, value * value);
}

static double arc_cosine(double value)
{
    if (value > 0.5) {
        return 2.0 * arc_sine_small(__builtin_sqrt((1.0 - value) * 0.5));
    }
    if (value < -0.5) {
        return half_turn - 2.0 * arc_sine_small(__builtin_sqrt((1.0 + value) * 0.5));
    }
    return quarter_turn - arc_sine_small(value);
}

double msdf_cube_root(double value)
{
    union {
        double real;
        unsigned long long bits;
    } guess;
    double root, cube;
    int i;
    if (!(value > 0.0)) {
        return value;
    }
    guess.real = value;
    guess.bits = guess.bits / 3 + cube_root_guess_bias;
    root = guess.real;
    for (i = 0; i < cube_root_steps; i += 1) {
        cube = root * root * root;
        root = root * (cube + 2.0 * value) / (2.0 * cube + value);
    }
    return root;
}

void msdf_solve_quadratic(double square_factor, double linear_factor, double constant, double roots[2])
{
    double half, discriminant;
    roots[1] = __builtin_nan("");
    if (square_factor == 0.0 || __builtin_fabs(linear_factor) > 1e12 * __builtin_fabs(square_factor)) {
        roots[0] = -constant / linear_factor;
        return;
    }
    half = 0.5 * linear_factor;
    discriminant = half * half - square_factor * constant;
    if (discriminant == 0.0) {
        roots[0] = -half / square_factor;
        return;
    }
    roots[0] = (-half - __builtin_sqrt(discriminant)) / square_factor;
    roots[1] = (-half + __builtin_sqrt(discriminant)) / square_factor;
}

static void three_real_roots(double depressed, double resolvent, double shift, double roots[3])
{
    double ratio = resolvent / __builtin_sqrt(depressed * depressed * depressed);
    double angle, square, cosine, sine, magnitude;
    ratio = ratio < -1.0 ? -1.0 : ratio > 1.0 ? 1.0 : ratio;
    angle = arc_cosine(ratio) * (1.0 / 3.0);
    square = angle * angle;
    cosine = polynomial(cosine_terms, circle_term_count, square);
    sine = angle * polynomial(sine_terms, circle_term_count, square);
    magnitude = -2.0 * __builtin_sqrt(depressed);
    roots[0] = magnitude * cosine - shift;
    roots[1] = magnitude * (-0.5 * cosine - root_three_half * sine) - shift;
    roots[2] = magnitude * (-0.5 * cosine + root_three_half * sine) - shift;
}

static void one_real_root(double depressed, double resolvent, double shift, double roots[3])
{
    double radical = __builtin_sqrt(resolvent * resolvent - depressed * depressed * depressed);
    double upper = (resolvent < 0.0 ? 1.0 : -1.0) * msdf_cube_root(__builtin_fabs(resolvent) + radical);
    double lower = upper == 0.0 ? 0.0 : depressed / upper;
    roots[0] = (upper + lower) - shift;
    roots[1] = __builtin_nan("");
    roots[2] = __builtin_nan("");
    if (upper == lower || __builtin_fabs(upper - lower) < 0.000000000001 * __builtin_fabs(upper + lower)) {
        roots[1] = -0.5 * (upper + lower) - shift;
    }
}

void msdf_solve_cubic(const double factors[3], double roots[3])
{
    double square = factors[0] * factors[0];
    double depressed = (1.0 / 9.0) * (square - 3.0 * factors[1]);
    double resolvent = (1.0 / 54.0) * (factors[0] * (2.0 * square - 9.0 * factors[1]) + 27.0 * factors[2]);
    double shift = factors[0] * (1.0 / 3.0);
    if (resolvent * resolvent < depressed * depressed * depressed) {
        three_real_roots(depressed, resolvent, shift, roots);
        return;
    }
    one_real_root(depressed, resolvent, shift, roots);
}

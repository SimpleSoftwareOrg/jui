#include "ctest/ctest.h"
#include "text/msdf/src/internal.h"

enum { cubics = 200000, root_count = 3, shift_left = 13, shift_right = 7, shift_last = 17, fraction_drop = 11 };

static const double fraction_unit = 9007199254740992.0;
static const uint64_t dice_start = 88172645463325252u;
static uint64_t dice;

static double chance(void) {
    dice ^= dice << shift_left;
    dice ^= dice >> shift_right;
    dice ^= dice << shift_last;
    return (double)(dice >> fraction_drop) / fraction_unit;
}

static double nearest_gap(const double *among, double value) {
    double best = __builtin_inf();
    for (int32_t index = 0; index < root_count; index++) {
        double gap = __builtin_fabs(among[index] - value);
        best = gap < best ? gap : best;
    }
    return best;
}

static double size_of(const double *wanted) {
    double size = 0.0;
    for (int32_t index = 0; index < root_count; index++) {
        size = __builtin_fabs(wanted[index]) > size ? __builtin_fabs(wanted[index]) : size;
    }
    return size;
}

static double farthest_miss(const double *wanted, bool every) {
    double factors[root_count] = {-(wanted[0] + wanted[1] + wanted[2]), wanted[0] * wanted[1] + wanted[0] * wanted[2] + wanted[1] * wanted[2],
                                  -wanted[0] * wanted[1] * wanted[2]};
    double found[root_count];
    msdf_solve_cubic(factors, found);
    double worst = 0.0;
    for (int32_t index = 0; index < root_count; index++) {
        double missed = every || index == root_count - 1 ? nearest_gap(found, wanted[index]) : 0.0;
        double invented = found[index] == found[index] ? nearest_gap(wanted, found[index]) : 0.0;
        worst = missed > worst ? missed : worst;
        worst = invented > worst ? invented : worst;
    }
    return worst / size_of(wanted);
}

static double worst_of(double low_spread, double high_spread, double third_spread, bool every) {
    double worst = 0.0;
    dice = dice_start;
    for (int32_t round = 0; round < cubics; round++) {
        double first = 1.0 + chance();
        double spread = low_spread + (high_spread - low_spread) * chance();
        double third = first - third_spread * (1.0 + chance());
        double sign = chance() < 0.5 ? -1.0 : 1.0;
        double wanted[root_count] = {sign * first, sign * (first + spread), sign * third};
        double miss = farthest_miss(wanted, every);
        worst = miss > worst ? miss : worst;
    }
    return worst;
}

static void three_roots_apart_are_exact(ctest_t *test) {
    CHECK(test, worst_of(0.1, 3.0, 0.1, true) < 1e-12);
    CHECK(test, worst_of(0.1, 0.2, 1e6, true) < 1e-8);
}

static void two_roots_that_nearly_meet_are_close_or_absent(ctest_t *test) {
    CHECK(test, worst_of(0.0, 0.0, 0.5, false) < 1e-7);
    CHECK(test, worst_of(1e-12, 1e-6, 0.5, false) < 1e-7);
    CHECK(test, worst_of(1e-6, 1e-2, 0.5, true) < 1e-7);
}

static void three_roots_that_nearly_meet_are_close_or_absent(ctest_t *test) {
    CHECK(test, worst_of(0.0, 0.0, 1e-7, false) < 1e-4);
    CHECK(test, worst_of(0.0, 1e-4, 1e-4, false) < 1e-3);
}

static void roots_placed_evenly_are_exact(ctest_t *test) {
    const double wanted[root_count] = {-1.0, 0.0, 1.0};
    CHECK(test, farthest_miss(wanted, true) < 1e-15);
}

CTEST_SUITE("solver",
            { "three_roots_apart_are_exact", three_roots_apart_are_exact },
            { "two_roots_that_nearly_meet_are_close_or_absent", two_roots_that_nearly_meet_are_close_or_absent },
            { "three_roots_that_nearly_meet_are_close_or_absent", three_roots_that_nearly_meet_are_close_or_absent },
            { "roots_placed_evenly_are_exact", roots_placed_evenly_are_exact })

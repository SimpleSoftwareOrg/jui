#include "ctest/ctest.h"
#include "tools/frame_cost/src/bench.h"

static void refusal_and_overflow_abort(ctest_t *test) {
    CHECK(test, frame_cost_counts_ok(0, 0));
    CHECK(test, !frame_cost_counts_ok(1, 0));
    CHECK(test, !frame_cost_counts_ok(0, 1));
    CHECK(test, !frame_cost_counts_ok(2, 3));
}

int main(int argc, char **argv) {
    const ctest_case_t cases[] = {
        { "refusal_and_overflow_abort", refusal_and_overflow_abort },
    };
    return ctest_run(argc, argv, "frame_cost_test", cases, sizeof cases / sizeof cases[0]);
}

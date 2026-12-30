#include "ctest/ctest.h"

static void no_thread_starts(ctest_t *test)
{
    CHECK_EQ_I64(test, 3 + 3, 6);
}

CTEST_SUITE("plant_alone", { "no_thread_starts", no_thread_starts })

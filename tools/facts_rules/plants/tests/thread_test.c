#include <pthread.h>
#include <stddef.h>

#include "ctest/ctest.h"

static void *work(void *given)
{
    *(int *)given = 6;
    return NULL;
}

static void a_thread_writes(ctest_t *test)
{
    pthread_t thread;
    int sum = 0;
    CHECK_EQ_I64(test, pthread_create(&thread, NULL, work, &sum), 0);
    CHECK_EQ_I64(test, pthread_join(thread, NULL), 0);
    CHECK_EQ_I64(test, sum, 6);
}

CTEST_SUITE("plant_thread", { "a_thread_writes", a_thread_writes })

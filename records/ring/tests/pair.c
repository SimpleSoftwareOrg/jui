#include "records/ring/tests/pair.h"

#include <pthread.h>

bool pair_run(PairBody first, PairBody second, void *argument) {
    pthread_t first_thread;
    pthread_t second_thread;
    if (pthread_create(&first_thread, NULL, first, argument) != 0) {
        return false;
    }
    bool started = pthread_create(&second_thread, NULL, second, argument) == 0;
    bool joined = !started || pthread_join(second_thread, NULL) == 0;
    return pthread_join(first_thread, NULL) == 0 && started && joined;
}

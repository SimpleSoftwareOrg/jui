#ifndef JUI_RECORDS_RING_TESTS_PAIR_H
#define JUI_RECORDS_RING_TESTS_PAIR_H

#include <stdbool.h>

typedef void *(*PairBody)(void *argument);

__attribute__((warn_unused_result)) bool pair_run(PairBody first, PairBody second, void *argument);

#endif

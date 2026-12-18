#pragma once
#include <stddef.h>
typedef struct { unsigned state[2]; } mbstate_t;
typedef unsigned wint_t;
#define WEOF 0xFFFFFFFFu

#ifndef GOOD_H
#define GOOD_H

#include <stdint.h>

#define GOOD_ROW_LIMIT 64
#define GOOD_HALF(value) ((value) / 2)

static const char good_slashes[] = "http://example.org/* not a comment */";

static const float good_scale = 1.5e-3f;
static const uint64_t good_mask = 0xFFull;

uint32_t good_rows(uint32_t index);

#endif

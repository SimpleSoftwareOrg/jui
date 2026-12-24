#ifndef JUI_PROTOCOL_BIGNUM_H
#define JUI_PROTOCOL_BIGNUM_H

#include "protocol/src/internal.h"

enum { limb_base = 1000000000 };

typedef struct {
    uint32_t *limbs;
    uint32_t count;
} Bignum;

void big_multiply(Bignum *big, uint32_t factor);

#endif

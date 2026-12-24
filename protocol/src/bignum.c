#include "protocol/src/bignum.h"

enum { limb_cap = protocol_limb_cap };

void big_multiply(Bignum *big, uint32_t factor) {
    uint64_t carry = 0;
    for (uint32_t i = 0; i < big->count; i++) {
        uint64_t product = (uint64_t)big->limbs[i] * factor + carry;
        big->limbs[i] = product % limb_base;
        carry = product / limb_base;
    }
    while (carry > 0 && big->count < limb_cap) {
        big->limbs[big->count] = carry % limb_base;
        carry /= limb_base;
        big->count++;
    }
}

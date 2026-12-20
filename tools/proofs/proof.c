#include "tools/proofs/proof.h"

uint32_t proof_any_below(uint32_t limit) {
    uint32_t value = proof_any_word();
    __CPROVER_assume(value < limit);
    return value;
}

uint32_t proof_bytes(uint8_t *bytes, uint32_t capacity) {
    for (uint32_t index = 0; index < capacity; index++) {
        bytes[index] = proof_any_byte();
    }
    return proof_any_below(capacity + 1);
}

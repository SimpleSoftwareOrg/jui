#include "protocol/src/slots.h"

enum { fnv_prime = 16777619 };

uint32_t hash_text(uint32_t hash, const ProtocolText *text) {
    for (uint32_t i = 0; i < text->length; i++) {
        hash = (hash ^ text->bytes[i]) * fnv_prime;
    }
    return hash;
}

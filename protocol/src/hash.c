#include "protocol/src/slots.h"

enum { fnv_prime = 16777619 };

static const uint32_t fnv_offset = 2166136261;

uint32_t hash_text(uint32_t hash, const ProtocolText *text) {
    for (uint32_t i = 0; i < text->length; i++) {
        hash = (hash ^ text->bytes[i]) * fnv_prime;
    }
    return hash;
}

uint32_t slot_hash(uint32_t surface, const ProtocolText *text) {
    return hash_text(fnv_offset ^ surface, text) & index_mask;
}

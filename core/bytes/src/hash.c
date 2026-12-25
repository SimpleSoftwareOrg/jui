#include "core/bytes/bytes.h"

static const uint32_t hash_basis = 2166136261u;
static const uint32_t hash_prime = 16777619u;
static const uint64_t mix_prime = 1099511628211u;

uint32_t jui_bytes_hash_raw(const uint8_t *bytes, uint32_t length) {
    uint32_t hash = hash_basis;
    for (uint32_t i = 0; i < length; i++) {
        hash = (hash ^ bytes[i]) * hash_prime;
    }
    return hash;
}

uint64_t jui_bytes_mix_raw(uint64_t hash, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        hash = (hash ^ bytes[i]) * mix_prime;
    }
    return hash;
}

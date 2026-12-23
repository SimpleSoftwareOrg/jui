#include "core/bytes/bytes.h"

static const uint32_t hash_basis = 2166136261u;
static const uint32_t hash_prime = 16777619u;
static const uint64_t mix_prime = 1099511628211u;

uint32_t jui_bytes_hash(JuiBytes bytes) {
    uint32_t hash = hash_basis;
    for (uint32_t i = 0; i < bytes.length; i++) {
        hash = (hash ^ bytes.bytes[i]) * hash_prime;
    }
    return hash;
}

uint64_t jui_bytes_mix(uint64_t hash, JuiBytes bytes) {
    for (uint32_t i = 0; i < bytes.length; i++) {
        hash = (hash ^ bytes.bytes[i]) * mix_prime;
    }
    return hash;
}

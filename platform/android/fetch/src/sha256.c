#include <string.h>

#include "platform/android/fetch/fetch.h"

enum sha256_constants {
    schedule_words = 64,
    word_bits = 32,
    byte_bits = 8,
    word_bytes = 4,
    length_bytes = 8,
    padding_mark = 0x80,
    byte_mask = 0xFF,
    message_words = 16,
    early_lag = 15,
    late_lag = 2,
    middle_lag = 7
};

enum sha256_shifts {
    early_first = 7,
    early_second = 18,
    early_shift = 3,
    late_first = 17,
    late_second = 19,
    late_shift = 10,
    sum_e_first = 6,
    sum_e_second = 11,
    sum_e_third = 25,
    sum_a_first = 2,
    sum_a_second = 13,
    sum_a_third = 22
};

enum sha256_slots { slot_a, slot_b, slot_c, slot_d, slot_e, slot_f, slot_g, slot_h };

static const uint32_t initial_state[fetch_state_words] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                                          0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

static const uint32_t round_constants[schedule_words] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
    0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
    0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

static uint32_t rotate(uint32_t value, uint32_t count) {
    return (value >> count) | (value << (word_bits - count));
}

static uint32_t big_endian(const uint8_t *bytes) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < word_bytes; index++) {
        value = value << byte_bits | bytes[index];
    }
    return value;
}

static void expand(const uint8_t *block, uint32_t *schedule) {
    for (uint32_t index = 0; index < message_words; index++) {
        schedule[index] = big_endian(block + index * word_bytes);
    }
    for (uint32_t index = message_words; index < schedule_words; index++) {
        uint32_t early = schedule[index - early_lag];
        uint32_t late = schedule[index - late_lag];
        uint32_t small_early = rotate(early, early_first) ^ rotate(early, early_second) ^ (early >> early_shift);
        uint32_t small_late = rotate(late, late_first) ^ rotate(late, late_second) ^ (late >> late_shift);
        schedule[index] = schedule[index - message_words] + small_early + schedule[index - middle_lag] + small_late;
    }
}

static void step(uint32_t *work, uint32_t constant, uint32_t word) {
    uint32_t sum_e = rotate(work[slot_e], sum_e_first) ^ rotate(work[slot_e], sum_e_second) ^ rotate(work[slot_e], sum_e_third);
    uint32_t choose = (work[slot_e] & work[slot_f]) ^ (~work[slot_e] & work[slot_g]);
    uint32_t first = work[slot_h] + sum_e + choose + constant + word;
    uint32_t sum_a = rotate(work[slot_a], sum_a_first) ^ rotate(work[slot_a], sum_a_second) ^ rotate(work[slot_a], sum_a_third);
    uint32_t majority = (work[slot_a] & work[slot_b]) ^ (work[slot_a] & work[slot_c]) ^ (work[slot_b] & work[slot_c]);
    for (uint32_t index = slot_h; index > slot_a; index--) {
        work[index] = work[index - 1];
    }
    work[slot_e] += first;
    work[slot_a] = first + sum_a + majority;
}

static void compress(struct fetch_sha256 *hash) {
    uint32_t schedule[schedule_words];
    uint32_t work[fetch_state_words];
    expand(hash->block, schedule);
    memcpy(work, hash->state, sizeof work);
    for (uint32_t index = 0; index < schedule_words; index++) {
        step(work, round_constants[index], schedule[index]);
    }
    for (uint32_t index = 0; index < fetch_state_words; index++) {
        hash->state[index] += work[index];
    }
}

void fetch_sha256_start(struct fetch_sha256 *hash) {
    memcpy(hash->state, initial_state, sizeof hash->state);
    hash->total = 0;
    hash->filled = 0;
}

void fetch_sha256_add(struct fetch_sha256 *hash, const uint8_t *bytes, uint32_t length) {
    hash->total += length;
    for (uint32_t taken = 0; taken < length;) {
        uint32_t room = fetch_block_bytes - hash->filled;
        uint32_t count = length - taken < room ? length - taken : room;
        memcpy(hash->block + hash->filled, bytes + taken, count);
        hash->filled += count;
        taken += count;
        if (hash->filled == fetch_block_bytes) {
            compress(hash);
            hash->filled = 0;
        }
    }
}

static void pad(struct fetch_sha256 *hash) {
    uint64_t bits = hash->total * byte_bits;
    hash->block[hash->filled] = padding_mark;
    hash->filled++;
    memset(hash->block + hash->filled, 0, fetch_block_bytes - hash->filled);
    if (hash->filled > (uint32_t)fetch_block_bytes - (uint32_t)length_bytes) {
        compress(hash);
        memset(hash->block, 0, fetch_block_bytes);
    }
    for (uint32_t index = 0; index < length_bytes; index++) {
        hash->block[fetch_block_bytes - 1 - index] = (uint8_t)(bits >> (index * byte_bits) & byte_mask);
    }
    compress(hash);
}

void fetch_sha256_finish(struct fetch_sha256 *hash, uint8_t *digest) {
    pad(hash);
    for (uint32_t index = 0; index < fetch_digest_bytes; index++) {
        uint32_t shift = (word_bytes - 1 - index % word_bytes) * byte_bits;
        digest[index] = (uint8_t)(hash->state[index / word_bytes] >> shift & byte_mask);
    }
}

void fetch_sha256(const uint8_t *bytes, uint32_t length, uint8_t *digest) {
    struct fetch_sha256 hash;
    fetch_sha256_start(&hash);
    fetch_sha256_add(&hash, bytes, length);
    fetch_sha256_finish(&hash, digest);
}

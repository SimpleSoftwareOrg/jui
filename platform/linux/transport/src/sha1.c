#include <string.h>

#include "platform/linux/transport/src/internal.h"

enum {
    block_bytes = 64,
    block_words = 16,
    state_words = 5,
    round_count = 80,
    round_group = 20,
    word_bits = 32,
    byte_bits = 8,
    word_bytes = 4,
    length_bytes = 8,
    pad_byte = 128,
    back_three = 13,
    back_eight = 8,
    back_fourteen = 2,
    rotate_mix = 5,
    rotate_carry = 30,
    group_majority = 2,
    base64_bits = 6,
    base64_mask = 63,
    base64_group = 3,
    base64_chars = 4,
    guid_bytes = 36
};

static const uint32_t start_state[state_words] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
static const uint32_t round_keys[round_count / round_group] = {0x5A827999, 0x6ED9EBA1, 0x8F1BBCDC, 0xCA62C1D6};
static const uint8_t alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const uint8_t websocket_guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

static uint32_t rotate(uint32_t value, uint32_t count) {
    return (value << count) | (value >> (word_bits - count));
}

static uint32_t mix(uint32_t round, uint32_t second, uint32_t third, uint32_t fourth) {
    uint32_t group = round / round_group;
    if (group == 0) {
        return (second & third) | (~second & fourth);
    }
    if (group == group_majority) {
        return (second & third) | (second & fourth) | (third & fourth);
    }
    return second ^ third ^ fourth;
}

static uint32_t schedule(uint32_t *words, uint32_t round) {
    uint32_t slot = round % block_words;
    if (round >= block_words) {
        uint32_t mixed = words[(slot + back_three) % block_words] ^ words[(slot + back_eight) % block_words] ^
                         words[(slot + back_fourteen) % block_words] ^ words[slot];
        words[slot] = rotate(mixed, 1);
    }
    return words[slot];
}

static uint32_t load_big(const uint8_t *bytes) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < word_bytes; i++) {
        value = (value << byte_bits) | bytes[i];
    }
    return value;
}

static void sha1_block(uint32_t *state, const uint8_t *block) {
    uint32_t words[block_words];
    uint32_t vars[state_words];
    for (uint32_t i = 0; i < block_words; i++) {
        words[i] = load_big(block + i * word_bytes);
    }
    memcpy(vars, state, sizeof vars);
    for (uint32_t round = 0; round < round_count; round++) {
        uint32_t next = rotate(vars[0], rotate_mix) + mix(round, vars[1], vars[2], vars[3]) + vars[state_words - 1] +
                        round_keys[round / round_group] + schedule(words, round);
        memmove(vars + 1, vars, sizeof vars - sizeof vars[0]);
        vars[2] = rotate(vars[2], rotate_carry);
        vars[0] = next;
    }
    for (uint32_t i = 0; i < state_words; i++) {
        state[i] += vars[i];
    }
}

static void sha1_tail(uint32_t *state, const uint8_t *rest, uint32_t length, uint64_t total) {
    uint8_t tail[2 * block_bytes];
    memset(tail, 0, sizeof tail);
    memcpy(tail, rest, length);
    tail[length] = pad_byte;
    uint32_t used = length + 1 + length_bytes <= block_bytes ? block_bytes : 2 * block_bytes;
    uint64_t bits = total * byte_bits;
    for (uint32_t i = 0; i < length_bytes; i++) {
        tail[used - 1 - i] = (bits >> (i * byte_bits)) & UINT8_MAX;
    }
    for (uint32_t place = 0; place < used; place += block_bytes) {
        sha1_block(state, tail + place);
    }
}

void sha1_digest(const uint8_t *bytes, uint32_t length, uint8_t *digest) {
    uint32_t state[state_words];
    memcpy(state, start_state, sizeof state);
    uint32_t place = 0;
    for (; length - place >= block_bytes; place += block_bytes) {
        sha1_block(state, bytes + place);
    }
    sha1_tail(state, bytes + place, length - place, length);
    for (uint32_t i = 0; i < sha1_digest_bytes; i++) {
        uint32_t shift = (word_bytes - 1 - i % word_bytes) * byte_bits;
        digest[i] = (state[i / word_bytes] >> shift) & UINT8_MAX;
    }
}

static void put_group(uint32_t group, uint32_t count, uint8_t *out) {
    for (uint32_t i = 0; i < base64_chars; i++) {
        uint32_t shift = (base64_chars - 1 - i) * base64_bits;
        out[i] = i <= count ? alphabet[(group >> shift) & base64_mask] : '=';
    }
}

void base64_encode(const uint8_t *bytes, uint32_t length, uint8_t *out) {
    uint32_t written = 0;
    for (uint32_t place = 0; place < length; place += base64_group) {
        uint32_t count = length - place < base64_group ? length - place : base64_group;
        uint32_t group = 0;
        for (uint32_t i = 0; i < base64_group; i++) {
            group = (group << byte_bits) | (i < count ? bytes[place + i] : 0);
        }
        put_group(group, count, out + written);
        written += base64_chars;
    }
}

void transport_websocket_accept(const uint8_t *key, uint8_t *accept) {
    uint8_t joined[transport_key_bytes + guid_bytes];
    uint8_t digest[sha1_digest_bytes];
    memcpy(joined, key, transport_key_bytes);
    memcpy(joined + transport_key_bytes, websocket_guid, guid_bytes);
    sha1_digest(joined, sizeof joined, digest);
    base64_encode(digest, sizeof digest, accept);
}

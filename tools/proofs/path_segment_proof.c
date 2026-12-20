#include "core/data/data.h"
#include "core/data/src/path.h"
#include "tools/proofs/proof.h"

enum {
    segment_capacity = 6,
    key_capacity = 6,
    decoded_capacity = 4
};

static uint8_t segment_bytes[segment_capacity];
static uint8_t key_bytes[key_capacity];
static uint8_t decoded[decoded_capacity];

static void check_index(JuiBytes segment) {
    uint32_t limit = proof_any_below(jui_data_length_cap);
    uint32_t index = 0;
    if (path_index_below(segment, &index, limit)) {
        __CPROVER_assert(index <= limit, "an index is at most its limit");
        __CPROVER_assert(segment.bytes[0] >= '0' && segment.bytes[0] <= '9', "an index starts with a digit");
    }
}

static void check_key(JuiBytes segment) {
    JuiBytes key = {key_bytes, proof_bytes(key_bytes, key_capacity)};
    if (path_is_key(segment, key)) {
        __CPROVER_assert(key.length <= segment.length, "a segment is never shorter than the key it names");
    }
}

int main(void) {
    JuiBytes segment = {segment_bytes, proof_bytes(segment_bytes, segment_capacity)};
    uint32_t length = 0;
    if (path_decode(segment, decoded, decoded_capacity, &length)) {
        __CPROVER_assert(length <= decoded_capacity && length <= segment.length, "decoding stays inside its buffer");
    }
    check_key(segment);
    check_index(segment);
    (void)path_forbidden(segment);
    return 0;
}

#include <string.h>

#include "core/data/data.h"
#include "core/data/src/path.h"
#include "tools/proofs/proof.h"

enum {
    path_capacity = 10,
    key_capacity = 4,
    decoded_capacity = 6
};

static uint8_t path_bytes[path_capacity];
static uint8_t key_bytes[key_capacity];
static uint8_t decoded[decoded_capacity];

static bool plain(JuiBytes segment) {
    return memchr(segment.bytes, '~', segment.length) == NULL;
}

static void check_index(JuiBytes segment) {
    uint32_t limit = proof_any_below(jui_data_length_cap);
    uint32_t index = 0;
    if (path_index_below(segment, &index, limit)) {
        __CPROVER_assert(index <= limit, "an index is at most its limit");
        __CPROVER_assert(segment.bytes[0] >= '0' && segment.bytes[0] <= '9', "an index starts with a digit");
    }
}

static void check_segment(JuiBytes path, JuiBytes segment) {
    __CPROVER_assert(segment.length > 0 && segment.bytes >= path.bytes, "a segment is not empty and starts inside the path");
    __CPROVER_assert(segment.bytes + segment.length <= path.bytes + path.length, "a segment ends inside the path");
    __CPROVER_assert(memchr(segment.bytes, '/', segment.length) == NULL, "a segment holds no slash");
    uint32_t length = 0;
    if (path_decode(segment, decoded, decoded_capacity, &length)) {
        __CPROVER_assert(length <= decoded_capacity && length <= segment.length, "decoding stays inside its buffer");
    }
    __CPROVER_assert(!plain(segment) || path_is_key(segment, segment), "a plain segment names its own key");
    JuiBytes key = {key_bytes, proof_bytes(key_bytes, key_capacity)};
    __CPROVER_assert(!path_is_key(segment, key) || !plain(segment) || key.length == segment.length, "a plain key match has its length");
    check_index(segment);
    (void)path_forbidden(segment);
}

int main(void) {
    JuiBytes path = {path_bytes, proof_bytes(path_bytes, path_capacity)};
    uint32_t offset = 0;
    uint32_t before = 0;
    JuiBytes segment = {0, 0};
    while (path_next(path, &offset, &segment)) {
        __CPROVER_assert(offset > before && offset <= path.length, "each segment moves forward inside the path");
        before = offset;
        check_segment(path, segment);
    }
    __CPROVER_assert(jui_data_paths_related(path, path), "a path is related to itself");
    return 0;
}

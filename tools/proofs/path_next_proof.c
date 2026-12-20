#include "core/data/data.h"
#include "core/data/src/path.h"
#include "tools/proofs/proof.h"

enum {
    path_capacity = 8
};

static uint8_t path_bytes[path_capacity];

static void check_segment(JuiBytes path, JuiBytes segment) {
    __CPROVER_assert(segment.length > 0 && segment.bytes >= path.bytes, "a segment is not empty and starts inside the path");
    __CPROVER_assert(segment.bytes + segment.length <= path.bytes + path.length, "a segment ends inside the path");
    __CPROVER_assert(segment.bytes[0] != '/' && segment.bytes[segment.length - 1] != '/', "a segment has no slash at either end");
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
    __CPROVER_assert(offset == path.length, "the walk ends at the end of the path");
    return 0;
}

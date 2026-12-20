#include "core/data/data.h"
#include "tools/proofs/proof.h"
#include "tools/proofs/seed.h"

enum {
    path_capacity = 8,
    pointer_capacity = 24,
    surface = 0
};

static JuiData data;
static uint8_t path[path_capacity];
static uint8_t pointer[pointer_capacity];

static void check_pointer(uint32_t found) {
    uint32_t length = pointer_capacity;
    bool fits = jui_data_pointer(&data, found, pointer, &length);
    __CPROVER_assert(length <= pointer_capacity, "the pointer stays inside its buffer");
    __CPROVER_assert(!fits || jui_data_find(&data, jui_data_root(&data, surface), (JuiBytes){pointer, length}) == found,
                     "the pointer of a found node finds it again");
}

static uint32_t resolve(uint32_t base, JuiBytes asked) {
    uint32_t found = jui_data_find(&data, base, asked);
    __CPROVER_assert(found == jui_data_none || found < jui_data_node_cap, "find returns a node or none");
    if (found != jui_data_none) {
        __CPROVER_assert(jui_data_kind(&data, found) != jui_kind_absent, "find returns a live node");
        check_pointer(found);
    }
    return found;
}

int main(void) {
    jui_data_init(&data);
    __CPROVER_assume(jui_data_open(&data, surface) == jui_data_ok);
    __CPROVER_assert(seed_items(&data, surface) == jui_data_ok, "the seed fits");
    JuiBytes asked = {path, proof_bytes(path, path_capacity)};
    uint32_t scope = resolve(jui_data_root(&data, surface), asked);
    if (scope != jui_data_none) {
        JuiBytes relative = {path, proof_bytes(path, path_capacity)};
        resolve(scope, relative);
    }
    return 0;
}

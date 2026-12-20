#include "core/data/data.h"
#include "tools/proofs/proof.h"
#include "tools/proofs/seed.h"

enum {
    path_capacity = 6,
    value_capacity = 12,
    surface = 0
};

static JuiData data;
static uint8_t path[path_capacity];
static uint8_t value[value_capacity];

static void check_bounds(void) {
    __CPROVER_assert(jui_data_nodes_used(&data) <= jui_data_node_cap, "nodes stay within their pool");
    __CPROVER_assert(jui_arena_used(&data.arena) <= jui_data_arena_capacity, "text stays within its arena");
}

static JuiScalar any_scalar(void) {
    JuiScalar scalar = {(JuiKind)proof_any_below(jui_kind_array + 1), proof_any_byte() != 0, {0, 0}, {value, 0}};
    scalar.number.mantissa = (int64_t)proof_any_word();
    scalar.number.scale = proof_any_word();
    scalar.text.length = proof_bytes(value, value_capacity);
    return scalar;
}

int main(void) {
    jui_data_init(&data);
    __CPROVER_assume(jui_data_open(&data, surface) == jui_data_ok);
    __CPROVER_assert(seed_items(&data, surface) == jui_data_ok, "the seed fits");
    JuiBytes where = {path, proof_bytes(path, path_capacity)};
    JuiBytes written = {value, proof_bytes(value, value_capacity)};
    JuiDataStatus status = jui_data_set(&data, surface, where, written);
    __CPROVER_assert(status <= jui_data_full, "set answers a known status");
    check_bounds();
    JuiScalar scalar = any_scalar();
    status = jui_data_put(&data, surface, where, &scalar);
    __CPROVER_assert(status <= jui_data_full, "put answers a known status");
    check_bounds();
    jui_data_close(&data, surface);
    __CPROVER_assert(jui_data_nodes_used(&data) == 0, "closing the surface frees every node");
    return 0;
}

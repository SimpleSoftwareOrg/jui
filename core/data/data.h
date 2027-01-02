#ifndef JUI_CORE_DATA_DATA_H
#define JUI_CORE_DATA_DATA_H

#include <stdbool.h>
#include <stdint.h>

#include "core/arena/arena.h"
#include "core/bytes/bytes.h"

enum {
    jui_data_node_cap = 2048,
    jui_data_arena_capacity = 32768,
    jui_data_surface_cap = 16,
    jui_data_index_limit = 10000,
    jui_data_length_cap = 16777216,
    jui_data_segment_cap = 32,
    jui_data_path_bytes = 512,
    jui_data_scale_cap = 18,
    jui_number_base = 10,
    jui_data_handle_cap = 2 * jui_data_node_cap
};

static const uint32_t jui_data_none = UINT32_MAX;

typedef enum {
    jui_kind_absent,
    jui_kind_null,
    jui_kind_bool,
    jui_kind_number,
    jui_kind_string,
    jui_kind_object,
    jui_kind_array
} JuiKind;

typedef enum {
    jui_data_ok,
    jui_data_unchanged,
    jui_data_invalid,
    jui_data_full
} JuiDataStatus;

typedef struct {
    int64_t mantissa;
    uint32_t scale;
} JuiNumber;

typedef struct {
    JuiKind kind;
    bool flag;
    JuiNumber number;
    JuiBytes text;
} JuiScalar;

typedef struct {
    uint32_t parent[jui_data_node_cap];
    uint32_t first[jui_data_node_cap];
    uint32_t next[jui_data_node_cap];
    JuiKind kind[jui_data_node_cap];
    uint32_t slot[jui_data_node_cap];
    uint32_t count[jui_data_node_cap];
    JuiNumber number[jui_data_node_cap];
    uint32_t roots[jui_data_surface_cap];
    uint32_t free_head;
    uint32_t used;
    uint32_t offsets[jui_data_handle_cap];
    uint8_t bytes[jui_data_arena_capacity];
    JuiArena arena;
    uint8_t path_text[jui_data_path_bytes];
    uint32_t segment_start[jui_data_segment_cap];
    uint32_t segment_length[jui_data_segment_cap];
    uint32_t segment_count;
} JuiData;

void jui_data_init(JuiData *data);
__attribute__((warn_unused_result)) JuiDataStatus jui_data_open(JuiData *data, uint32_t surface);
void jui_data_close(JuiData *data, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t jui_data_root(const JuiData *data, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t jui_data_find_raw(const JuiData *data, uint32_t base, const uint8_t *bytes, uint32_t length);
typedef struct {
    uint32_t surface;
    const uint8_t *bytes;
    uint32_t length;
    bool list;
} JuiDataPlace;

__attribute__((warn_unused_result)) JuiDataStatus jui_data_put(JuiData *data, uint32_t surface, JuiBytes path, const JuiScalar *value);
__attribute__((warn_unused_result)) JuiDataStatus jui_data_put_at(JuiData *data, const JuiDataPlace *place, const JuiScalar *value);
__attribute__((warn_unused_result)) JuiDataStatus jui_data_remove_raw(JuiData *data, uint32_t surface, const uint8_t *bytes,
                                                                      uint32_t length);
__attribute__((warn_unused_result)) JuiDataStatus jui_data_remove_at(JuiData *data, const JuiDataPlace *place);

__attribute__((warn_unused_result)) JuiKind jui_data_kind(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) bool jui_data_flag(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) bool jui_data_secret(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_data_hide(JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) JuiNumber jui_data_number(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) JuiBytes jui_data_text(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) JuiBytes jui_data_key(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_data_count(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_data_item(const JuiData *data, uint32_t node, uint32_t index);
__attribute__((warn_unused_result)) uint32_t jui_data_declared(const JuiData *data, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_data_nodes_used(const JuiData *data);
__attribute__((warn_unused_result)) bool jui_data_paths_related_raw(const uint8_t *left, uint32_t left_length, const uint8_t *right,
                                                                    uint32_t right_length);
__attribute__((warn_unused_result)) bool jui_data_pointer(const JuiData *data, uint32_t node, uint8_t *out, uint32_t *length);
__attribute__((warn_unused_result)) bool jui_number_from_double(double value, JuiNumber *number);
__attribute__((warn_unused_result)) double jui_number_to_double_raw(int64_t mantissa, uint32_t scale);

__attribute__((warn_unused_result)) static inline uint32_t jui_data_find(const JuiData *data, uint32_t base, JuiBytes path) {
    return jui_data_find_raw(data, base, path.bytes, path.length);
}

__attribute__((warn_unused_result)) static inline JuiDataStatus jui_data_remove(JuiData *data, uint32_t surface, JuiBytes path) {
    return jui_data_remove_raw(data, surface, path.bytes, path.length);
}

__attribute__((warn_unused_result)) static inline bool jui_data_paths_related(JuiBytes left, JuiBytes right) {
    return jui_data_paths_related_raw(left.bytes, left.length, right.bytes, right.length);
}

__attribute__((warn_unused_result)) static inline double jui_number_to_double(JuiNumber number) {
    return jui_number_to_double_raw(number.mantissa, number.scale);
}

#endif

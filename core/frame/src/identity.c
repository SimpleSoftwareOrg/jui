#include "core/frame/identity.h"

#include <string.h>

enum {
    fold_bits = 32,
    id_mask = 0x7fffffff
};

static const uint64_t mix_factor = 0x9e3779b97f4a7c15u;

static uint64_t mixed(uint64_t hash, uint32_t word) {
    uint64_t product = (hash ^ word) * mix_factor;
    return product ^ product >> fold_bits;
}

static uint32_t identity_from(uint64_t hash) {
    uint32_t words[sizeof hash / sizeof(uint32_t)];
    memcpy(words, &hash, sizeof words);
    uint32_t identity = words[0] & id_mask;
    return identity != 0 ? identity : 1;
}

uint32_t jui_frame_identity(const JuiFrame *frame, uint32_t node) {
    uint64_t hash = mix_factor;
    while (node < frame->nodes) {
        hash = mixed(mixed(hash, frame->row[node]), frame->item[node]);
        node = frame->parent[node];
    }
    return identity_from(hash);
}

uint32_t jui_frame_row_parent(const JuiFrame *frame, const JuiA11yRow *entry) {
    return identity_from(mixed(mixed(jui_frame_identity(frame, entry->node), entry->row), 0));
}

uint32_t jui_frame_row_identity(const JuiFrame *frame, const JuiA11yRow *entry) {
    return identity_from(mixed(mixed(jui_frame_identity(frame, entry->node), entry->row), entry->column));
}

#include "tools/scenario/invariants/invariants.h"

static const uint32_t place_mix = 0x01000193;

static uint32_t list_of(const JuiFrame *frame, uint32_t node) {
    uint32_t child = node;
    uint32_t parent = frame->parent[child];
    while (parent < frame->nodes && ((frame->item[parent] ^ frame->item[child]) & ~(uint32_t)jui_dialog_bit) == 0) {
        child = parent;
        parent = frame->parent[child];
    }
    return parent;
}

uint32_t invariant_place(const JuiFrame *frame, uint32_t node) {
    uint32_t indexes[jui_frame_level_cap];
    uint32_t count = 0;
    while (node < frame->nodes && frame->index[node] != jui_row_none && count < jui_frame_level_cap) {
        indexes[count++] = frame->index[node];
        node = list_of(frame, node);
    }
    uint32_t place = jui_row_none;
    while (count > 0) {
        place = (place + 1) * place_mix + indexes[--count];
    }
    return place;
}

#include "parts.h"

__attribute__((noinline, minsize)) static uint32_t entry_of(const JuiFrame *frame, uint32_t node) {
    uint32_t index = 0;
    while (index < frame->gutter_count && (frame->gutters[index].row != frame->row[node] || frame->gutters[index].item != frame->item[node])) {
        index++;
    }
    return index;
}

void gutters_recall(JuiFrame *frame) {
    uint32_t kept = 0;
    for (uint32_t node = 0; node < frame->nodes && kept < frame->gutter_count; node++) {
        uint32_t index = entry_of(frame, node);
        if (index >= kept && index < frame->gutter_count) {
            JuiGutter found = frame->gutters[index];
            frame->gutters[index] = frame->gutters[kept];
            frame->gutters[kept] = found;
            kept++;
            frame->again[node] |= jui_round_narrow;
        }
    }
    frame->gutter_count = kept;
}

bool gutters_hold(JuiFrame *frame, uint32_t node, uint32_t height) {
    uint32_t index = entry_of(frame, node);
    if (index == frame->gutter_count) {
        return false;
    }
    const JuiGutter *noted = &frame->gutters[index];
    if (noted->box == frame->size[node] && height >= noted->height) {
        return true;
    }
    frame->gutter_count--;
    frame->gutters[index] = frame->gutters[frame->gutter_count];
    return false;
}

void gutters_note(JuiFrame *frame, uint32_t node, uint32_t height) {
    if (entry_of(frame, node) == frame->gutter_count && frame->gutter_count < jui_scroll_cap) {
        frame->gutters[frame->gutter_count] = (JuiGutter){frame->row[node], frame->item[node], frame->size[node], height};
        frame->gutter_count++;
    }
}

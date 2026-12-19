#include "parts.h"

void overlay_layer(SdkNode node, uint32_t layer) {
    (void)node;
    (void)layer;
}

void overlay_trap(SdkNode node) {
    (void)node;
}

bool overlay_escape(uint32_t kind, uint32_t argument) {
    (void)argument;
    return kind == sdk_event_count;
}

bool overlay_context(uint32_t kind, uint32_t argument) {
    (void)argument;
    return kind == sdk_event_count;
}

uint32_t overlay_elapsed(SdkNode node) {
    (void)node;
    return 0;
}

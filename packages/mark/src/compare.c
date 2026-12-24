#include "compare.h"

#include "catalog.h"
#include "packages/shared/shared.h"

void mark_compare_constrain(SdkNode node, SdkSize max) {
    (void)max;
    shared_stub_hide_children(node);
}

SdkSize mark_compare_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, mark_compare_label, max);
}

void mark_compare_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, mark_compare_label, point, size);
}

uint32_t mark_compare_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

#include "diff_view.h"

#include "catalog.h"
#include "packages/shared/shared.h"

void code_diff_view_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize code_diff_view_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, code_diff_view_label, max);
}

void code_diff_view_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, code_diff_view_label, point, size);
}

uint32_t code_diff_view_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

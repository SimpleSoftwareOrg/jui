#include "sparkline.h"

#include "catalog.h"
#include "packages/shared/shared.h"

void work_sparkline_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize work_sparkline_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, work_sparkline_label, max);
}

void work_sparkline_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, work_sparkline_label, point, size);
}

uint32_t work_sparkline_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

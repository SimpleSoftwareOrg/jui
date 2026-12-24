#include "spans.h"

#include "catalog.h"
#include "packages/shared/shared.h"

void track_spans_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize track_spans_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, track_spans_label, max);
}

void track_spans_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, track_spans_label, point, size);
}

uint32_t track_spans_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

#include "badge.h"

#include "catalog.h"
#include "packages/shared/shared.h"

void work_badge_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize work_badge_measure(SdkNode node, SdkSize max) {
    return shared_stub_measure(node, work_badge_text, max);
}

void work_badge_paint(SdkNode node, SdkPoint point, SdkSize size) {
    shared_stub_paint(node, work_badge_text, point, size);
}

uint32_t work_badge_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

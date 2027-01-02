#ifndef JUI_PACKAGES_MARK_SRC_COMPARE_H
#define JUI_PACKAGES_MARK_SRC_COMPARE_H

#include "core/sdk/sdk.h"

enum {
    mark_compare_writes = 0
};

void mark_compare_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize mark_compare_measure(SdkNode node, SdkSize max);
void mark_compare_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t mark_compare_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

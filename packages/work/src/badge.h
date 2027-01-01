#ifndef JUI_PACKAGES_WORK_SRC_BADGE_H
#define JUI_PACKAGES_WORK_SRC_BADGE_H

#include "core/sdk/sdk.h"

enum {
    work_badge_writes = 0
};

void work_badge_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_badge_measure(SdkNode node, SdkSize max);
void work_badge_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_badge_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

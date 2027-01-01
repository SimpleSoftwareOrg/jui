#ifndef JUI_PACKAGES_WORK_SRC_PACE_BAR_H
#define JUI_PACKAGES_WORK_SRC_PACE_BAR_H

#include "core/sdk/sdk.h"

enum {
    work_pace_bar_writes = 0
};

void work_pace_bar_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_pace_bar_measure(SdkNode node, SdkSize max);
void work_pace_bar_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_pace_bar_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

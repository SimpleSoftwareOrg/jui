#ifndef JUI_PACKAGES_WORK_SRC_SPARKLINE_H
#define JUI_PACKAGES_WORK_SRC_SPARKLINE_H

#include "core/sdk/sdk.h"

enum {
    work_sparkline_writes = 0
};

void work_sparkline_constrain(SdkNode node, SdkSize max);
SdkSize work_sparkline_measure(SdkNode node, SdkSize max);
void work_sparkline_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t work_sparkline_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

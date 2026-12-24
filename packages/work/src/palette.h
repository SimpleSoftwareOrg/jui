#ifndef JUI_PACKAGES_WORK_SRC_PALETTE_H
#define JUI_PACKAGES_WORK_SRC_PALETTE_H

#include "core/sdk/sdk.h"

enum {
    work_palette_writes = 0
};

void work_palette_constrain(SdkNode node, SdkSize max);
SdkSize work_palette_measure(SdkNode node, SdkSize max);
void work_palette_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t work_palette_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

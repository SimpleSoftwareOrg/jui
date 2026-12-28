#ifndef JUI_PACKAGES_WORK_SRC_SPLIT_BAR_H
#define JUI_PACKAGES_WORK_SRC_SPLIT_BAR_H

#include "core/sdk/sdk.h"

enum {
    work_split_bar_writes = 0,
    work_split_part_writes = 0
};

SdkSize work_split_bar_measure(SdkNode node, SdkSize max);
void work_split_bar_paint(SdkNode node, SdkPoint point, SdkSize size);

SdkSize work_split_part_measure(SdkNode node, SdkSize max);
void work_split_part_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif

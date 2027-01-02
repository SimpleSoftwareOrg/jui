#ifndef JUI_PACKAGES_WORK_SRC_SPLIT_BAR_H
#define JUI_PACKAGES_WORK_SRC_SPLIT_BAR_H

#include "core/sdk/sdk.h"

enum {
    work_split_bar_writes = 0,
    work_split_part_writes = 0
};

__attribute__((warn_unused_result)) SdkSize work_split_bar_measure(SdkNode node, SdkSize max);
void work_split_bar_paint(SdkNode node, SdkPoint point, SdkSize size);

__attribute__((warn_unused_result)) SdkSize work_split_part_measure(SdkNode node, SdkSize max);
void work_split_part_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif

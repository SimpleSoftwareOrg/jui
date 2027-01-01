#ifndef JUI_PACKAGES_WORK_SRC_MOVE_LIST_H
#define JUI_PACKAGES_WORK_SRC_MOVE_LIST_H

#include "core/sdk/sdk.h"

enum {
    work_move_list_writes = 0
};

void work_move_list_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_move_list_measure(SdkNode node, SdkSize max);
void work_move_list_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_move_list_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

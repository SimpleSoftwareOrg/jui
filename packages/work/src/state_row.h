#ifndef JUI_PACKAGES_WORK_SRC_STATE_ROW_H
#define JUI_PACKAGES_WORK_SRC_STATE_ROW_H

#include "core/sdk/sdk.h"

enum {
    work_state_row_writes = 0
};

void work_state_row_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_state_row_measure(SdkNode node, SdkSize max);
void work_state_row_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_state_row_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

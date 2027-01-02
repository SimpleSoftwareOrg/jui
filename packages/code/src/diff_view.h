#ifndef JUI_PACKAGES_CODE_SRC_DIFF_VIEW_H
#define JUI_PACKAGES_CODE_SRC_DIFF_VIEW_H

#include "core/sdk/sdk.h"

enum {
    code_diff_view_writes = 0
};

void code_diff_view_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize code_diff_view_measure(SdkNode node, SdkSize max);
void code_diff_view_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t code_diff_view_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

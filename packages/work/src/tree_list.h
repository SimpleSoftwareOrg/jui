#ifndef JUI_PACKAGES_WORK_SRC_TREE_LIST_H
#define JUI_PACKAGES_WORK_SRC_TREE_LIST_H

#include "core/sdk/sdk.h"

enum {
    work_tree_list_writes = 0
};

void work_tree_list_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_tree_list_measure(SdkNode node, SdkSize max);
void work_tree_list_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_tree_list_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

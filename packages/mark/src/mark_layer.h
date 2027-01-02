#ifndef JUI_PACKAGES_MARK_SRC_MARK_LAYER_H
#define JUI_PACKAGES_MARK_SRC_MARK_LAYER_H

#include "core/sdk/sdk.h"

enum {
    mark_mark_layer_writes = 0
};

void mark_mark_layer_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize mark_mark_layer_measure(SdkNode node, SdkSize max);
void mark_mark_layer_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t mark_mark_layer_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

#ifndef JUI_PACKAGES_TRACK_SRC_STEP_MAP_H
#define JUI_PACKAGES_TRACK_SRC_STEP_MAP_H

#include "core/sdk/sdk.h"

enum {
    track_step_map_writes = 0
};

void track_step_map_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize track_step_map_measure(SdkNode node, SdkSize max);
void track_step_map_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t track_step_map_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

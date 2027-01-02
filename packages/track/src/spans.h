#ifndef JUI_PACKAGES_TRACK_SRC_SPANS_H
#define JUI_PACKAGES_TRACK_SRC_SPANS_H

#include "core/sdk/sdk.h"

enum {
    track_spans_writes = 0
};

void track_spans_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize track_spans_measure(SdkNode node, SdkSize max);
void track_spans_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t track_spans_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

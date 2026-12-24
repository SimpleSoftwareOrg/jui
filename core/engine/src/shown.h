#ifndef JUI_CORE_ENGINE_SRC_SHOWN_H
#define JUI_CORE_ENGINE_SRC_SHOWN_H

#include "parts.h"

typedef enum {
    shown_unknown,
    shown_nothing,
    shown_target
} ShownFound;

void shown_gone(JuiEngine *engine);
void shown_record(JuiEngine *engine, const RecordsHeader *header);
void shown_handed(JuiEngine *engine);
ShownFound shown_find(const JuiEngine *engine, SdkPoint point, uint64_t time, JuiShownTarget *found);

#endif

#ifndef JUI_CORE_ENGINE_SRC_SHOWN_H
#define JUI_CORE_ENGINE_SRC_SHOWN_H

#include "parts.h"

enum {
    shown_deleted = 1
};

typedef enum {
    shown_unknown,
    shown_nothing,
    shown_target
} ShownFound;

void shown_gone(JuiEngine *engine);
void shown_record(JuiEngine *engine, const RecordsHeader *header);
void shown_applied(JuiEngine *engine, const RecordsHeader *header);
void shown_handed(JuiEngine *engine);
void shown_expect(JuiEngine *engine, uint32_t row, uint32_t item, uint64_t time);
ShownFound shown_find(const JuiEngine *engine, SdkPoint point, uint64_t time, JuiShownTarget *found);

#endif

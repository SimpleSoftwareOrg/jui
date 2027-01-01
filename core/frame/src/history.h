#ifndef JUI_CORE_FRAME_SRC_HISTORY_H
#define JUI_CORE_FRAME_SRC_HISTORY_H

#include "context.h"

static const uint32_t history_none = UINT32_MAX;

void history_record(const LocalBatch *batch);
void history_hint(uint32_t kind, uint32_t caret);
void history_caret(uint32_t caret);
void history_replay(JuiEngine *engine, const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool history_put(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t node);
__attribute__((warn_unused_result)) double history_number(const JuiData *data, uint32_t node);

#endif

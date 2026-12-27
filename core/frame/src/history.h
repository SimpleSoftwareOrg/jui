#ifndef JUI_CORE_FRAME_SRC_HISTORY_H
#define JUI_CORE_FRAME_SRC_HISTORY_H

#include "context.h"

static const uint32_t history_none = UINT32_MAX;

void history_record(const LocalBatch *batch);
void history_pass_masked(const LocalBatch *batch);
void history_hint(uint32_t kind, uint32_t caret);
void history_caret(uint32_t caret);
void history_replay(JuiEngine *engine, const uint8_t *bytes, uint32_t length, bool count_refused);
bool history_put(RecordsWriter *writer, uint32_t surface, JuiBytes path, uint32_t node);
double history_number(const JuiData *data, uint32_t node);

#endif

#ifndef JUI_CORE_ENGINE_SRC_PARTS_H
#define JUI_CORE_ENGINE_SRC_PARTS_H

#include "core/engine/engine.h"

void parts_constrain(const JuiEngine *engine, uint32_t node, SdkSize max);
SdkSize parts_measure(const JuiEngine *engine, uint32_t node, SdkSize max);
bool parts_paint(const JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size);
uint32_t parts_event(const JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument);
uint32_t parts_min(uint32_t first, uint32_t second);
void build_frame(JuiEngine *engine);
void passes_run(JuiEngine *engine);
void input_pointer(JuiEngine *engine, uint32_t phase, SdkPoint point, uint32_t amount);
void input_key(JuiEngine *engine, uint32_t key);
void input_text(JuiEngine *engine, uint32_t code_point);

#endif

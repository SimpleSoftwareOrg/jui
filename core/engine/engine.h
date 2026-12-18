#ifndef JUI_CORE_ENGINE_ENGINE_H
#define JUI_CORE_ENGINE_ENGINE_H

#include "core/frame/frame.h"

void jui_engine_init(JuiEngine *engine);
JuiApplyStatus jui_engine_apply(JuiEngine *engine, JuiBytes record);
void jui_engine_frame(JuiEngine *engine);

#endif

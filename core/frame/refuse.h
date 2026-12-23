#ifndef JUI_CORE_FRAME_REFUSE_H
#define JUI_CORE_FRAME_REFUSE_H

#include "core/frame/frame.h"

void jui_frame_refuse(JuiFrame *frame, JuiLimit limit, uint32_t cap, uint32_t node);
SdkSize jui_frame_window(const JuiEngine *engine);

#endif

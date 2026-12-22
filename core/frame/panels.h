#ifndef JUI_CORE_FRAME_PANELS_H
#define JUI_CORE_FRAME_PANELS_H

#include "core/frame/frame.h"

bool jui_frame_overlay_rect(const JuiFrame *frame, uint32_t overlay, JuiRect *rect);
void jui_frame_overlay_fit(JuiEngine *engine, uint32_t overlay);

#endif

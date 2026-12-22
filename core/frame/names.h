#ifndef JUI_CORE_FRAME_NAMES_H
#define JUI_CORE_FRAME_NAMES_H

#include "core/frame/frame.h"

void jui_frame_name_from_content(JuiFrame *frame);
void jui_frame_name_stops(JuiEngine *engine);
bool jui_frame_hinted_invalid(const JuiFrame *frame, uint32_t node);
void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name);
void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node);
void jui_frame_hint(JuiEngine *engine, uint32_t node);

#endif

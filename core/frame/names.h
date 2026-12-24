#ifndef JUI_CORE_FRAME_NAMES_H
#define JUI_CORE_FRAME_NAMES_H

#include "core/frame/frame.h"

enum { jui_name_unread = UINT16_MAX, jui_text_unread = jui_frame_text_bytes };

JuiBytes jui_frame_name(JuiEngine *engine, uint32_t node, uint32_t offset, uint32_t length);
void jui_frame_leave_out(JuiFrame *frame, uint32_t node);
bool jui_frame_left_out(const JuiFrame *frame, uint32_t node);
void jui_frame_name_stops(JuiEngine *engine);
uint32_t jui_frame_hinted_by(const JuiFrame *frame, uint32_t node);
bool jui_frame_hinted_invalid(const JuiFrame *frame, uint32_t node);
void jui_frame_keep_wrong(JuiEngine *engine, uint32_t node);
void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name);
void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node);
void jui_frame_hint(JuiEngine *engine, uint32_t node);

#endif

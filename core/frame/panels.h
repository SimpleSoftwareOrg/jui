#ifndef JUI_CORE_FRAME_PANELS_H
#define JUI_CORE_FRAME_PANELS_H

#include "core/frame/frame.h"

bool jui_frame_passes(uint32_t node, uint32_t slot);
bool jui_frame_is_pane(const JuiFrame *frame, uint32_t node);
uint32_t jui_frame_host(const JuiFrame *frame, uint32_t node);
bool jui_frame_faced(const JuiFrame *frame, uint32_t pane);
void jui_frame_mark_pane(JuiFrame *frame, uint32_t node);
uint32_t jui_frame_pane_of(const JuiFrame *frame, uint32_t node);
bool jui_frame_overlay_rect(const JuiFrame *frame, uint32_t overlay, JuiRect *rect);
uint32_t jui_frame_overlay_over(const JuiFrame *frame, SdkPoint point, SdkSize size);
void jui_frame_overlay_fit(JuiEngine *engine, uint32_t overlay);
bool jui_frame_opening(const JuiFrame *frame, uint32_t node);

#endif

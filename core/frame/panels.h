#ifndef JUI_CORE_FRAME_PANELS_H
#define JUI_CORE_FRAME_PANELS_H

#include "core/frame/frame.h"

__attribute__((warn_unused_result)) bool jui_frame_passes(uint32_t node, uint32_t slot);
__attribute__((warn_unused_result)) bool jui_frame_is_pane(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_host(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_faced(const JuiFrame *frame, uint32_t pane);
void jui_frame_mark_pane(JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_pane_of(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_overlay_rect(const JuiFrame *frame, uint32_t overlay, JuiRect *rect);
__attribute__((warn_unused_result)) uint32_t jui_frame_overlay_over(const JuiFrame *frame, SdkPoint point, SdkSize size);
void jui_frame_overlay_fit(JuiEngine *engine, uint32_t overlay);
__attribute__((warn_unused_result)) bool jui_frame_opening(const JuiFrame *frame, uint32_t node);

#endif

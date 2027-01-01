#ifndef JUI_CORE_FRAME_SELECTION_H
#define JUI_CORE_FRAME_SELECTION_H

#include "core/frame/frame.h"

__attribute__((warn_unused_result)) uint32_t jui_frame_selection_of(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_selection_items(const JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_selection_container(const JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_inked(const JuiEngine *engine, uint32_t node, uint32_t style);
__attribute__((warn_unused_result)) bool jui_frame_selection_chosen(const JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_row_open(uint32_t node);
void jui_frame_selection_item(JuiEngine *engine, uint32_t node);
void jui_frame_selection_announce(JuiEngine *engine, uint32_t node);

#endif

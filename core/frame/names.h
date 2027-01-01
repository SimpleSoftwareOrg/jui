#ifndef JUI_CORE_FRAME_NAMES_H
#define JUI_CORE_FRAME_NAMES_H

#include "core/frame/frame.h"

enum { jui_name_unread = UINT16_MAX, jui_text_unread = jui_frame_text_bytes };

__attribute__((warn_unused_result)) JuiBytes jui_frame_name(JuiEngine *engine, uint32_t node, uint32_t offset, uint32_t length);
void jui_frame_leave_out(JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_left_out(const JuiFrame *frame, uint32_t node);
void jui_frame_name_stops(JuiEngine *engine);
enum {
    jui_try_plain = 0,
    jui_try_sends = 1,
    jui_try_held = 2
};

__attribute__((warn_unused_result)) uint32_t jui_frame_hinted_by(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_hinted_invalid(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_try(uint32_t node, uint32_t how);
__attribute__((warn_unused_result)) bool jui_frame_in_flow(SdkNode child);
void jui_frame_row(SdkNode child, uint32_t row);
__attribute__((warn_unused_result)) JuiRect jui_frame_ground(SdkNode node, SdkPoint point, SdkSize size);
void jui_frame_keep_wrong(JuiEngine *engine, uint32_t node);
void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name);
void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node);
void jui_frame_hint(JuiEngine *engine, uint32_t node);

#endif

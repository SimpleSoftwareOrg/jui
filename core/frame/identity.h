#ifndef JUI_CORE_FRAME_IDENTITY_H
#define JUI_CORE_FRAME_IDENTITY_H

#include "core/frame/frame.h"

__attribute__((warn_unused_result)) uint32_t jui_frame_identity(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_row_identity(const JuiFrame *frame, const JuiA11yRow *entry);
__attribute__((warn_unused_result)) uint32_t jui_frame_row_parent(const JuiFrame *frame, const JuiA11yRow *entry);

#endif

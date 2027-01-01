#ifndef JUI_CORE_ENGINE_SRC_PRESS_H
#define JUI_CORE_ENGINE_SRC_PRESS_H

#include "parts.h"

__attribute__((warn_unused_result)) uint32_t input_target_of_at(const JuiFrame *frame, SdkPoint point, const JuiTarget *only);
__attribute__((warn_unused_result)) uint32_t input_panel_at(const JuiFrame *frame, SdkPoint point, uint32_t index);
__attribute__((warn_unused_result)) SdkPoint input_relative(const JuiFrame *frame, const JuiTarget *target, SdkPoint point);
void input_focus_on(JuiEngine *engine, const JuiTarget *target);
void press_begin(JuiEngine *engine, const PointerInput *pointer);
void press_lifted(JuiEngine *engine, const PointerInput *pointer);
void press_hold(JuiEngine *engine, SdkPoint point, uint64_t time);
void press_drag(JuiEngine *engine, const PointerInput *pointer);
void press_end(JuiEngine *engine, const PointerInput *pointer);

#endif

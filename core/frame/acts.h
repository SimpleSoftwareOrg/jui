#ifndef JUI_CORE_FRAME_ACTS_H
#define JUI_CORE_FRAME_ACTS_H

#include "core/frame/frame.h"

uint16_t jui_act_hash(JuiEngine *engine, uint32_t node);
bool jui_act_changed(JuiEngine *engine, uint32_t node);
void jui_frame_send_again(JuiEngine *engine, uint32_t node, const JuiSent *sent);
bool jui_act_refused(JuiEngine *engine, uint32_t node, bool sends);

#endif

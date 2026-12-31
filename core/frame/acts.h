#ifndef JUI_CORE_FRAME_ACTS_H
#define JUI_CORE_FRAME_ACTS_H

#include "core/frame/frame.h"

uint16_t jui_act_hash(JuiEngine *engine, uint32_t node);
bool jui_act_changed(JuiEngine *engine, uint32_t node);
JuiNamed jui_row_name(const JuiTables *tables, uint32_t row);
uint32_t jui_row_named(const JuiTables *tables, uint32_t surface, JuiNamed control);
bool jui_act_refused(JuiEngine *engine, uint32_t node, bool sends);

#endif

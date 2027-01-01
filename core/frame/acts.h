#ifndef JUI_CORE_FRAME_ACTS_H
#define JUI_CORE_FRAME_ACTS_H

#include "core/frame/frame.h"

__attribute__((warn_unused_result)) uint16_t jui_act_hash(JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) bool jui_act_changed(JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) JuiNamed jui_row_name(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_row_named(const JuiTables *tables, uint32_t surface, JuiNamed control);
__attribute__((warn_unused_result)) bool jui_act_refused(JuiEngine *engine, uint32_t node, bool sends);

#endif

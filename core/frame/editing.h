#ifndef JUI_CORE_FRAME_EDITING_H
#define JUI_CORE_FRAME_EDITING_H

#include "core/frame/frame.h"

bool jui_frame_editor_at(const JuiEngine *engine, uint32_t node);
bool jui_frame_unchosen(const JuiEngine *engine);
bool jui_frame_editor_key(JuiEngine *engine, uint32_t key);
uint32_t jui_frame_editor_text(JuiEngine *engine, const JuiTextInput *input);
void jui_frame_editor_cut(JuiEngine *engine);
void jui_frame_editor_unread(JuiEngine *engine);
bool jui_frame_undo(JuiEngine *engine, uint32_t surface);
bool jui_frame_redo(JuiEngine *engine, uint32_t surface);
void jui_frame_history_forget(JuiEngine *engine, uint32_t surface);
void jui_frame_item_states_forget(JuiEngine *engine, uint32_t surface);
void jui_frame_row_states_forget(JuiEngine *engine, uint32_t row);
void jui_frame_agent_wrote(JuiEngine *engine, uint32_t surface, JuiBytes path);
void jui_frame_moved_states_forget(JuiEngine *engine, uint32_t component, uint32_t surface);
void jui_frame_local_texts_forget(JuiEngine *engine, uint32_t surface);
uint32_t jui_frame_history_state(const JuiEngine *engine, uint32_t surface);
void jui_frame_editor_pick(JuiEngine *engine, SdkPoint point, JuiPick pick);
bool jui_frame_edit_state(JuiEngine *engine, JuiEditState *state);
uint32_t jui_frame_value_node(JuiEngine *engine, uint32_t node, uint32_t slot);
void jui_frame_editor_note(JuiEngine *engine);
bool jui_frame_editor_carry(JuiEngine *engine);
const RecordsDataWrite *jui_frame_typed(JuiEngine *engine, const RecordsDataWrite *record, bool own);
void jui_frame_typed_note(JuiEngine *engine);
void jui_frame_typed_end(JuiEngine *engine, uint32_t node);
bool jui_frame_wants_keyboard(JuiEngine *engine);

#endif

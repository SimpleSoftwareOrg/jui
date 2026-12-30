#ifndef JUI_CORE_FRAME_SRC_EDIT_H
#define JUI_CORE_FRAME_SRC_EDIT_H

#include "context.h"

enum {
    edit_key_editor = 32768,
    edit_unread = 1,
    edit_money = 2
};

typedef struct {
    uint8_t *bytes;
    uint32_t length;
    uint32_t caret;
    uint32_t anchor;
    uint32_t points;
    uint32_t opened;
    uint32_t place;
} Edit;

static inline JuiBytes edit_text(const Edit *edit) {
    JuiBytes text = {edit->bytes, edit->length};
    return text;
}

uint32_t edit_low(const Edit *edit);
uint32_t edit_high(const Edit *edit);
uint32_t edit_room(const Edit *edit, uint32_t start, uint32_t end);
bool edit_replace(Edit *edit, uint32_t low, uint32_t high, JuiBytes insert);
uint32_t edit_encode(uint32_t code_point, uint8_t *out);
JuiBytes edit_shown(uint32_t node, uint32_t slot, uint32_t style);
uint32_t edit_plain(uint32_t style);
uint32_t edit_wrap_width(SdkNode node);
JuiBytes edit_held(JuiBytes text, uint32_t style, uint32_t width);
uint32_t edit_shift(uint32_t node, uint32_t slot, uint32_t style);
void edit_register(uint32_t node, uint32_t slot);
bool edit_open(Edit *edit);
bool edit_store(const Edit *edit);
void edit_select(uint32_t caret, uint32_t anchor);
void edit_follow(const Edit *old);
uint32_t edit_flags(void);
bool edit_masked(uint32_t node);
void edit_cut(void);
void edit_mark_money(void);
void edit_read(void);
uint32_t edit_loss(uint32_t node, uint32_t slot);
void edit_underline(uint32_t node, uint32_t slot, JuiRect rect, uint32_t style);

#endif

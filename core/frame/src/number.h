#ifndef JUI_CORE_FRAME_SRC_NUMBER_H
#define JUI_CORE_FRAME_SRC_NUMBER_H

#include "core/data/data.h"

enum {
    number_space = ' ',
    number_money = '$'
};

typedef struct {
    JuiBytes text;
    bool whole;
} NumberRead;

uint32_t number_sign(JuiBytes text, uint32_t *offset);
NumberRead number_read(JuiBytes text);

#endif

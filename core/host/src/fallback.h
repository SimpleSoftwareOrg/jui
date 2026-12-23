#ifndef JUI_CORE_HOST_SRC_FALLBACK_H
#define JUI_CORE_HOST_SRC_FALLBACK_H

#include "core/host/host.h"
#include "core/sdk/sdk.h"

SdkSize fallback_text_size(JuiBytes text, uint32_t style, uint32_t max_width);
uint32_t fallback_text_offset(JuiBytes text, uint32_t style, uint32_t index);
uint32_t fallback_text_index(JuiBytes text, uint32_t style, uint32_t offset);
uint32_t fallback_text_point(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t index);
uint32_t fallback_text_hit(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t point);
void text_forget(void);

#endif

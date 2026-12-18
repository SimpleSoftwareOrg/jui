#ifndef JUI_PLATFORM_WEB_STUB_STUB_CORE_H
#define JUI_PLATFORM_WEB_STUB_STUB_CORE_H

#include <stdint.h>

void jui_web_start(void);
uint8_t *jui_web_inbox(void);
uint32_t jui_web_inbox_capacity(void);
uint32_t jui_web_accept(uint32_t length);
uint32_t jui_web_frame(void);
uint8_t *jui_web_outbox(void);
uint32_t jui_web_outbox_take(void);
const uint32_t *jui_web_commands(void);
uint32_t jui_web_commands_take(void);
uint32_t jui_web_stat(uint32_t index);

#endif

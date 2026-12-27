#ifndef JUI_PLATFORM_WEB_PROTOCOL_GLUE_H
#define JUI_PLATFORM_WEB_PROTOCOL_GLUE_H

#include <stdint.h>

enum {
    glue_json_inbox_bytes = 16384,
    glue_pending_bytes = 2 * glue_json_inbox_bytes,
    glue_record_inbox_bytes = 32768
};

void proto_start(void);
void proto_press_session(uint32_t high, uint32_t low);
uint32_t proto_json_inbox_capacity(void);
uint8_t *proto_json_inbox_address(void);
uint32_t proto_feed(uint32_t length);
const uint8_t *proto_outbox_address(void);
uint32_t proto_failures(void);
uint32_t proto_record_inbox_capacity(void);
uint8_t *proto_record_inbox_address(void);
uint32_t proto_actions(uint32_t length);
uint32_t proto_json_take(void);
const uint8_t *proto_json_outbox_address(void);
uint32_t proto_restart(void);
uint32_t proto_act_lost(void);
void proto_discard(void);
uint32_t proto_idle(void);
uint32_t proto_capabilities(void);

#endif

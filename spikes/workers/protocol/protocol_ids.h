#ifndef JUI_WORKERS_PROTOCOL_IDS_H
#define JUI_WORKERS_PROTOCOL_IDS_H

#include <stdint.h>

uint32_t protocol_id_intern(const char *text, uint32_t length);
const char *protocol_id_text(uint32_t index, uint32_t *length);
uint32_t protocol_id_count(void);
uint32_t protocol_type_lookup(const char *text, uint32_t length);

#endif

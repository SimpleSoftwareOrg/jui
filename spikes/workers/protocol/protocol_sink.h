#ifndef JUI_WORKERS_PROTOCOL_SINK_H
#define JUI_WORKERS_PROTOCOL_SINK_H

#include <stdint.h>

void protocol_sink_start(void);
uint32_t protocol_sink_feed(const char *json, uint32_t length, uint8_t *outbox, uint32_t capacity);
const char *protocol_surface_text(uint32_t *length);
uint32_t protocol_sink_failures(void);

#endif

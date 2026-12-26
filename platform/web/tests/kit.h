#ifndef JUI_PLATFORM_WEB_TESTS_KIT_H
#define JUI_PLATFORM_WEB_TESTS_KIT_H

#include <stdint.h>

#include "records/records.h"

uint64_t kit_time(void);
void kit_set_time(uint64_t time);
void *kit_start(uint32_t kind);
RecordsSpan kit_text(const char *value);
RecordsSpan kit_tail(const uint8_t *bytes, uint32_t length);
void kit_open(void);
void kit_close(void);
uint32_t kit_send(void);
void kit_component(uint32_t slot, const char *identifier, const char *type);
void kit_property(uint32_t slot, const char *key, const char *value);
void kit_children(uint32_t slot, const uint32_t *list, uint32_t count);
void kit_viewport(uint32_t width, uint32_t height, uint32_t scale);
void kit_surface(void);
void kit_pointer(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons);
void kit_tick_at(uint64_t time);
void kit_tick(void);

#endif

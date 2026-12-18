#ifndef JUI_INSPECT_H
#define JUI_INSPECT_H

#include "jui_protocol.h"

#define JUI_WRITE_OVERFLOW 0xFFFFFFFFu

uint32_t jui_write_data(const struct jui_store *store, uint16_t node, char *out, uint32_t capacity);
uint32_t jui_write_component(const struct jui_store *store, uint16_t row, char *out, uint32_t capacity);
uint32_t jui_write_surface_components(const struct jui_store *store, uint8_t surface, char *out, uint32_t capacity);
uint32_t jui_check_store(const struct jui_store *store);

#endif

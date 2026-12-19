#ifndef JUI_PLATFORM_ANDROID_LINK_LINK_H
#define JUI_PLATFORM_ANDROID_LINK_LINK_H

#include <stdbool.h>
#include <stdint.h>

#include "records/records.h"

bool link_unwrap_event(uint8_t *record, uint32_t length);
uint32_t link_unwrap_all(uint8_t *records, uint32_t length);

#endif

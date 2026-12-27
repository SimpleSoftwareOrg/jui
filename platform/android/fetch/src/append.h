#ifndef JUI_PLATFORM_ANDROID_FETCH_SRC_APPEND_H
#define JUI_PLATFORM_ANDROID_FETCH_SRC_APPEND_H

#include <string.h>

#include "platform/android/fetch/fetch.h"

bool fetch_append(struct fetch_buffer *out, const uint8_t *bytes, uint32_t length);
static inline bool fetch_append_text(struct fetch_buffer *out, const char *text) {
    return fetch_append(out, (const uint8_t *)text, (uint32_t)strlen(text));
}
bool fetch_append_number(struct fetch_buffer *out, uint32_t value);

#endif

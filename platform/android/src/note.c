#include <android/log.h>
#include <string.h>
#include <sys/system_properties.h>
#include <time.h>

#include "internal.h"

enum note_constants { micros_per_second = 1000000, nanos_per_micro = 1000, millis_per_second = 1000, nanos_per_milli = 1000000 };

static const char *const note_tag = "jui";

void android_note(const char *what, int64_t first, int64_t second) {
    (void)__android_log_print(ANDROID_LOG_INFO, note_tag, "%s %lld %lld", what, (long long)first, (long long)second);
}

void android_note_text(const char *what, const uint8_t *bytes, uint32_t length, int64_t number) {
    int shown = length < android_text_bytes ? (int)length : (int)android_text_bytes;
    (void)__android_log_print(ANDROID_LOG_INFO, note_tag, "%s %lld [%.*s]", what, (long long)number, shown, (const char *)bytes);
}

void android_note_codepoint(const char *what, uint32_t codepoint) {
    (void)__android_log_print(ANDROID_LOG_INFO, note_tag, "%s U+%04X", what, (unsigned int)codepoint);
}

bool android_property_text(const char *name, char *value, uint32_t size) {
    char found[android_property_bytes];
    int length = __system_property_get(name, found);
    if (length <= 0 || (uint32_t)length >= size) {
        return false;
    }
    memcpy(value, found, (size_t)length + 1);
    return true;
}

bool android_property_on(const char *name) {
    char value[android_property_bytes];
    int length = __system_property_get(name, value);
    return length > 0 && strcmp(value, "1") == 0;
}

uint64_t android_now_micros(void) {
    struct timespec now = {0, 0};
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * micros_per_second + (uint64_t)now.tv_nsec / nanos_per_micro;
}

uint64_t android_wall_millis(void) {
    struct timespec now = {0, 0};
    if (clock_gettime(CLOCK_REALTIME, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * millis_per_second + (uint64_t)now.tv_nsec / nanos_per_milli;
}

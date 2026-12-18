#include <android/log.h>
#include <string.h>
#include <sys/system_properties.h>
#include <time.h>

#include "internal.h"

enum note_constants { micros_per_second = 1000000, nanos_per_micro = 1000 };

static const char *const note_tag = "jui";

void android_note(const char *what, int64_t first, int64_t second) {
    (void)__android_log_print(ANDROID_LOG_INFO, note_tag, "%s %lld %lld", what, (long long)first, (long long)second);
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

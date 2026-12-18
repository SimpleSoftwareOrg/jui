#include <android/native_activity.h>
#include <stddef.h>
#include <stdint.h>

#include "core/core.h"

void ANativeActivity_onCreate(ANativeActivity *activity, void *saved_state, size_t saved_state_size) {
    (void)saved_state;
    uint32_t saved_bytes = (uint32_t)saved_state_size;
    uint32_t first_half = jui_core_share_of_extent(saved_bytes, 2, 0);
    if (first_half <= saved_bytes) {
        ANativeActivity_finish(activity);
    }
}

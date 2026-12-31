#ifndef JUI_CORE_ENGINE_SRC_GLIDE_H
#define JUI_CORE_ENGINE_SRC_GLIDE_H

#include "parts.h"

enum { glide_raw_parts = jui_scale_unit / jui_pointer_unit };

int64_t glide_magnitude(int64_t value);
bool glide_bouncy(const JuiEngine *engine);
bool glide_fling(JuiEngine *engine, bool dragged);
void glide_rest(JuiEngine *engine);
void glide_to_clock(JuiEngine *engine, uint64_t time);

static inline bool glide_ios(const JuiEngine *engine) {
    return engine->preferences_record.scroll == records_scroll_ios;
}

static inline uint32_t glide_scale(const JuiEngine *engine) {
    return engine->scale > jui_scale_unit ? engine->scale : jui_scale_unit;
}

#endif

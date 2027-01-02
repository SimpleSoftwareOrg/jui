#ifndef JUI_CORE_ENGINE_SRC_GLIDE_H
#define JUI_CORE_ENGINE_SRC_GLIDE_H

#include "parts.h"

enum { glide_raw_parts = jui_scale_unit / jui_pointer_unit, glide_million = 1000000, ios_slop = 10 };

__attribute__((warn_unused_result)) int64_t glide_magnitude(int64_t value);
__attribute__((warn_unused_result)) bool glide_bouncy(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool glide_fling(JuiEngine *engine, bool dragged);
void glide_rest(JuiEngine *engine);
void glide_past(JuiEngine *engine, int64_t past);
__attribute__((warn_unused_result)) int32_t glide_part(const JuiEngine *engine, int64_t rest);
__attribute__((warn_unused_result)) int64_t glide_exact(const JuiEngine *engine, int64_t whole);
void glide_to_clock(JuiEngine *engine, uint64_t time);

__attribute__((warn_unused_result)) static inline bool glide_ios(const JuiEngine *engine) {
    return engine->preferences_record.scroll == records_scroll_ios;
}

__attribute__((warn_unused_result)) static inline uint32_t glide_scale(const JuiEngine *engine) {
    return engine->scale > jui_scale_unit ? engine->scale : jui_scale_unit;
}

#endif

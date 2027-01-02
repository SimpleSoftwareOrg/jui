#ifndef JUI_CORE_ENGINE_ENGINE_H
#define JUI_CORE_ENGINE_ENGINE_H

#include "core/frame/frame.h"

void jui_engine_init(JuiEngine *engine);
__attribute__((warn_unused_result)) JuiApplyStatus jui_engine_apply(JuiEngine *engine, JuiBytes record);
void jui_engine_frame(JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_engine_animating(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint64_t jui_engine_wake_at(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_engine_due(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint32_t jui_engine_answered(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint64_t jui_engine_hold_at(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_engine_follows(const JuiEngine *engine, const RecordsPointer *pointer);
__attribute__((warn_unused_result)) uint32_t jui_engine_take_requests(JuiEngine *engine);

typedef enum {
    jui_cursor_default,
    jui_cursor_pointer,
    jui_cursor_text,
    jui_cursor_column_resize,
    jui_cursor_count
} JuiCursor;

enum {
    jui_way_up = 1,
    jui_way_down = 2,
    jui_way_left = 4,
    jui_way_right = 8,
    jui_ways_all = 15
};

void jui_engine_signs_unknown(JuiEngine *engine, uint32_t node, const uint32_t *signs, uint32_t count);
void jui_engine_pictures_left(JuiEngine *engine, uint32_t draw, uint32_t shown);
__attribute__((warn_unused_result)) uint32_t jui_engine_cursor(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_engine_gliding(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint32_t jui_engine_ways(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint32_t jui_engine_target_at(const JuiEngine *engine, SdkPoint point);
__attribute__((warn_unused_result)) bool jui_engine_a11y_reaches(const JuiEngine *engine, uint32_t identity);

typedef enum {
    jui_package_ok,
    jui_package_slot,
    jui_package_abi,
    jui_package_catalog,
    jui_package_bounds,
    jui_package_shape
} JuiPackageStatus;

__attribute__((warn_unused_result)) JuiPackageStatus jui_engine_register(JuiEngine *engine, const SdkPackage *package);
__attribute__((warn_unused_result)) uint32_t jui_engine_wanted_catalog(JuiEngine *engine, JuiBytes *name);

#endif

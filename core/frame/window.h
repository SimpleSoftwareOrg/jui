#ifndef JUI_CORE_FRAME_WINDOW_H
#define JUI_CORE_FRAME_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"

typedef struct {
    uintptr_t start;
    uintptr_t end;
} JuiRange;

typedef struct {
    uint32_t node;
    uint32_t first;
    uint32_t count;
    uint32_t length;
    uint32_t array;
    JuiBytes path;
} JuiVisibleRange;

__attribute__((warn_unused_result)) static inline bool jui_frame_range_inside(JuiRange range, uintptr_t address, uintptr_t size) {
    return address >= range.start && address <= range.end && size <= range.end - address;
}

void jui_frame_package_window(JuiEngine *engine, const SdkPackage *package, uintptr_t start, uintptr_t end);
void jui_frame_package_windows_clear(void);
__attribute__((warn_unused_result)) const SdkPackage *jui_frame_package_of(const JuiEngine *engine, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_frame_list_path(const JuiEngine *engine, uint32_t node, JuiBytes *path);
__attribute__((warn_unused_result)) uint32_t jui_frame_list_of(const JuiEngine *engine, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_window_send(JuiEngine *engine, const JuiVisibleRange *seen);
void jui_frame_missing(JuiFrame *frame, uint32_t node);
void jui_frame_hide_unmounted(JuiFrame *frame, uint32_t node);
void jui_frame_hide_below(JuiFrame *frame, uint32_t node);
void jui_frame_show_children(JuiFrame *frame, uint32_t node);
void jui_frame_wake(JuiEngine *engine, uint64_t due);
void jui_frame_windows_turn(JuiEngine *engine);

#endif

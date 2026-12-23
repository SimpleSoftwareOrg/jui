#ifndef JUI_PACKAGES_LOG_TESTS_SCENE_H
#define JUI_PACKAGES_LOG_TESTS_SCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum {
    log_slot = 1,
    log_components = 1,
    buffer_bytes = 4096,
    basic_slot = 0,
    log_component_slot = 1,
    log_view_kind = 0,
    log_font_property = 3,
    log_diff_property = 4,
    log_font_code = 1,
    log_font_body = 2,
    view_width = 400,
    view_height = 400
};

extern JuiEngine engine;
extern uint32_t scene_failures;

void announce(uint64_t hash);
void scene_viewport_size(uint32_t width, uint32_t height);
void scene_property_number(uint32_t slot, uint32_t key, double number);
void scene_property_text(uint32_t slot, uint32_t key, const char *text);
void scene_key(uint32_t named);
void scene_scroll(int32_t delta_y);
void scene_log_view(bool body_font, bool diff);
JuiApplyStatus scene_append(const char *lines, uint32_t length, uint32_t count);

#endif

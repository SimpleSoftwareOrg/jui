#include "core/core.h"
#include "core/src/internal.h"
#include "render/render.h"

enum {
    font_alignment = 8
};

static _Alignas(8) uint8_t window[jui_core_font_window_bytes];
static uint32_t used;
static uint32_t reserved_file = jui_font_file_count;
static uint32_t reserved_start;
static uint32_t reserved_length;

void core_fonts_clear(void) {
    used = 0;
    reserved_file = jui_font_file_count;
    bool noted = core_tell(core_fonts_gone, (JuiBytes){0, 0});
    (void)noted;
}

uint32_t jui_web_font_window(void) {
    return core_address(window);
}

uint32_t jui_web_font_window_bytes(void) {
    return sizeof window;
}

uint32_t jui_web_font_reserve(uint32_t file, uint32_t length) {
    if (file >= jui_font_file_count || jui_fonts_present(file) || length == 0 || length > sizeof window - used) {
        return 0;
    }
    reserved_file = file;
    reserved_start = used;
    reserved_length = length;
    return core_address(window + used);
}

static uint32_t aligned(uint32_t length) {
    return (length + font_alignment - 1) / font_alignment * font_alignment;
}

uint32_t jui_web_font_commit(uint32_t file) {
    if (file != reserved_file || file >= jui_font_file_count) {
        return jui_core_font_unreserved;
    }
    reserved_file = jui_font_file_count;
    const uint8_t *bytes = window + reserved_start;
    if (!jui_fonts_add(file, bytes, reserved_length)) {
        return jui_core_font_refused;
    }
    uint32_t room = sizeof window - reserved_start;
    used = reserved_start + (aligned(reserved_length) < room ? aligned(reserved_length) : room);
    bool noted = core_tell(core_font_added, (JuiBytes){bytes, reserved_length});
    (void)noted;
    core_redraw();
    return jui_core_font_ok;
}

void jui_web_font_clear(void) {
    core_fonts_clear();
    core_open_atlas();
}

#ifndef JUI_CORE_CORE_H
#define JUI_CORE_CORE_H

#include <stdint.h>

#include "core/a11y/a11y.h"
#include "core/host/fonts.h"
#include "core/replay/replay.h"

enum {
    jui_core_inbox_bytes = 32768,
    jui_core_instance_cap = 256,
    jui_core_atlas_side = 512,
    jui_core_upload_bytes = 16384,
    jui_core_refused_bit = 31,
    jui_core_more_bit = 30,
    jui_core_frame_drawn = 1,
    jui_core_frame_again = 2,
    jui_core_frame_batch = 4,
    jui_core_package_slots = 16,
    jui_core_font_window_bytes = 163840,
    jui_core_cursor_gliding = 256,
    jui_core_cursor_closed_shift = 10,
    jui_core_edit_words = 15
};

typedef enum {
    jui_core_font_ok = 0,
    jui_core_font_unreserved = 1,
    jui_core_font_refused = 2
} JuiFontStatus;

typedef struct {
    uint32_t start;
    uint32_t end;
} JuiWindow;

extern const JuiWindow jui_core_windows[jui_core_package_slots];

__attribute__((warn_unused_result)) uint32_t jui_core_share_of_extent(uint32_t extent, uint32_t share_count, uint32_t share_index);

__attribute__((warn_unused_result)) uint8_t *jui_core_inbox(void);
__attribute__((warn_unused_result)) const JuiReplay *jui_core_replay(void);

void jui_web_start(void);
__attribute__((warn_unused_result)) uint32_t jui_web_theme(uint32_t theme, uint32_t density);
void jui_web_redraw(void);
void jui_web_device_lost(uint32_t time_ms);
void jui_web_device_returned(void);
__attribute__((warn_unused_result)) uint32_t jui_web_inbox(void);
__attribute__((warn_unused_result)) uint32_t jui_web_inbox_capacity(void);
__attribute__((warn_unused_result)) uint32_t jui_web_accept(uint32_t length);
__attribute__((warn_unused_result)) uint32_t jui_web_frame(void);
__attribute__((warn_unused_result)) uint32_t jui_web_wake_ms(void);
__attribute__((warn_unused_result)) uint32_t jui_web_answered(void);
__attribute__((warn_unused_result)) uint32_t jui_web_outbox(void);
__attribute__((warn_unused_result)) uint32_t jui_web_outbox_take(void);
__attribute__((warn_unused_result)) uint32_t jui_web_commands(void);
__attribute__((warn_unused_result)) uint32_t jui_web_commands_take(void);
__attribute__((warn_unused_result)) uint32_t jui_web_digest(uint32_t part);
__attribute__((warn_unused_result)) uint32_t jui_web_image_ready(uint32_t picture, uint32_t loaded);
__attribute__((warn_unused_result)) uint32_t jui_web_signs_ready(void);
__attribute__((warn_unused_result)) uint32_t jui_web_package_register(uint32_t slot, uint32_t descriptor);
__attribute__((warn_unused_result)) uint32_t jui_web_font_window(void);
__attribute__((warn_unused_result)) uint32_t jui_web_font_window_bytes(void);
__attribute__((warn_unused_result)) uint32_t jui_web_font_reserve(uint32_t file, uint32_t length);
__attribute__((warn_unused_result)) uint32_t jui_web_font_commit(uint32_t file);
void jui_web_font_clear(void);
__attribute__((warn_unused_result)) const JuiA11yMirror *jui_core_a11y(void);
__attribute__((warn_unused_result)) uint32_t jui_web_edit_state(void);
__attribute__((warn_unused_result)) uint32_t jui_web_replay_size(void);
__attribute__((warn_unused_result)) uint32_t jui_web_replay_export(uint32_t offset);

#endif

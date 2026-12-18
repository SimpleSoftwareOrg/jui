#ifndef JUI_CORE_CORE_H
#define JUI_CORE_CORE_H

#include <stdint.h>

#include "core/a11y/a11y.h"
#include "core/host/fonts.h"
#include "core/replay/replay.h"

enum {
    jui_core_inbox_bytes = 65536,
    jui_core_instance_cap = 2048,
    jui_core_atlas_side = 256,
    jui_core_refused_bit = 31,
    jui_core_frame_drawn = 1,
    jui_core_frame_again = 2,
    jui_core_package_slots = 8
};

typedef struct {
    uint32_t start;
    uint32_t end;
} JuiWindow;

extern const JuiWindow jui_core_windows[jui_core_package_slots];
const JuiFontFile *jui_core_font_files(void);

uint32_t jui_core_share_of_extent(uint32_t extent, uint32_t share_count, uint32_t share_index);

uint8_t *jui_core_inbox(void);
const JuiReplay *jui_core_replay(void);

void jui_web_start(void);
uint32_t jui_web_inbox(void);
uint32_t jui_web_inbox_capacity(void);
uint32_t jui_web_accept(uint32_t length);
uint32_t jui_web_frame(void);
uint32_t jui_web_outbox(void);
uint32_t jui_web_outbox_take(void);
uint32_t jui_web_commands(void);
uint32_t jui_web_commands_take(void);
uint32_t jui_web_digest(uint32_t part);
uint32_t jui_web_package_register(uint32_t slot, uint32_t descriptor);
const JuiA11yMirror *jui_core_a11y(void);

#endif

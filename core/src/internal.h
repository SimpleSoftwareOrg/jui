#ifndef JUI_CORE_SRC_INTERNAL_H
#define JUI_CORE_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "text/atlas/atlas.h"

enum core_moment { core_started, core_package_added, core_font_added, core_fonts_gone };

typedef struct {
    void (*hear)(const JuiEngine *engine, uint32_t moment, JuiBytes bytes);
    JuiApplyStatus (*apply)(JuiEngine *engine, JuiBytes record);
    void (*frame)(JuiEngine *engine);
} CoreListener;

extern const CoreListener core_listener;

__attribute__((warn_unused_result)) uint32_t core_address(const void *pointer);
void core_tell(uint32_t moment, JuiBytes bytes);
void core_redraw(void);
void core_open_atlas(void);
__attribute__((warn_unused_result)) struct text_atlas *core_atlas(void);
void core_atlas_reset(void);
void core_atlas_forget(void);
__attribute__((warn_unused_result)) bool core_atlas_announce(void);
__attribute__((warn_unused_result)) bool core_signs_send(void);
__attribute__((warn_unused_result)) bool core_glyphs_fill(uint32_t missing);
__attribute__((warn_unused_result)) bool core_glyphs_step(uint32_t missing);
void core_fonts_clear(void);
void core_blank_reset(void);
void core_blank_lost(uint32_t time_ms);
void core_blank_returned(void);
void core_blank_drawn(void);
__attribute__((warn_unused_result)) bool core_blank_refuses(JuiEngine *engine, JuiBytes record, uint32_t kind);
__attribute__((warn_unused_result)) bool core_publish_edit(JuiEngine *engine);
void core_edit_reset(void);

#endif

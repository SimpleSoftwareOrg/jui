#ifndef JUI_CORE_DRAW_DRAW_H
#define JUI_CORE_DRAW_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "core/host/fonts.h"

enum {
    jui_draw_glyph_rounds = 64,
    jui_draw_glyphs_per_round = 16
};

typedef struct {
    struct render_list list;
    struct text_atlas *atlas;
    uint32_t missing;
} JuiDrawing;

bool jui_draw_open(JuiDrawing *drawing, struct text_atlas *atlas, const JuiFontFile *files);
struct render_surface jui_draw_surface(const JuiEngine *engine, int32_t atlas_side);
bool jui_draw_frame(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity);
bool jui_draw_settle(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity);

#endif

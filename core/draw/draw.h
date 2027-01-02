#ifndef JUI_CORE_DRAW_DRAW_H
#define JUI_CORE_DRAW_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "core/host/fonts.h"
#include "render/paint/paint.h"

enum {
    jui_draw_glyph_rounds = 64,
    jui_draw_glyphs_per_round = 16,
    jui_draw_picture_cap = 64,
    jui_draw_picture_windows = 3,
    jui_draw_picture_texels = 1 << 22,
    jui_draw_picture_numbers = (1 << 24) - 1,
    jui_draw_batch_limit = 64,
    jui_draw_image_failed = 0,
    jui_draw_image_loaded = 1,
    jui_draw_image_again = 2
};

typedef struct {
    uint32_t key;
    uint32_t number;
    uint32_t gone;
    uint32_t size;
    uint32_t seen;
    uint32_t draw;
    uint32_t state;
} JuiPicture;

typedef struct {
    JuiPicture pictures[jui_draw_picture_cap];
    uint32_t numbered;
    uint32_t frame;
    uint32_t shown;
    uint32_t left;
} JuiImages;

typedef struct {
    JuiBytes url;
    uint32_t picture;
    uint32_t size;
    uint32_t fit;
    uint32_t box_width;
} JuiImageRequest;

typedef struct {
    struct render_list list;
    struct render_instance *storage;
    uint32_t capacity;
    uint32_t total;
    struct text_atlas *atlas;
    uint32_t missing;
    struct text_unknown unknown;
    JuiImages images;
    struct paint_image pictures[jui_draw_picture_cap];
    uint32_t picture_count;
    uint64_t painted;
} JuiDrawing;

void jui_draw_open(JuiDrawing *drawing, struct text_atlas *atlas);
__attribute__((warn_unused_result)) struct render_surface jui_draw_surface(const JuiEngine *engine, int32_t atlas_side);
__attribute__((warn_unused_result)) bool jui_draw_frame(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage,
                                                        uint32_t capacity);
__attribute__((warn_unused_result)) uint64_t jui_draw_digest(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint32_t jui_draw_batches(const JuiDrawing *drawing);
__attribute__((warn_unused_result)) bool jui_draw_batch(JuiDrawing *drawing, const JuiEngine *engine, uint32_t batch);
__attribute__((warn_unused_result)) bool jui_draw_image_request(JuiDrawing *drawing, const JuiEngine *engine, JuiImageRequest *request);
__attribute__((warn_unused_result)) bool jui_draw_image_ready(JuiDrawing *drawing, uint32_t number, uint32_t loaded);
void draw_images_open(JuiDrawing *drawing);
void jui_draw_images_lost(JuiDrawing *drawing);
void draw_images_resolve(JuiDrawing *drawing, const JuiEngine *engine, int32_t scale);
__attribute__((warn_unused_result)) bool jui_draw_settle(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage,
                                                         uint32_t capacity);

#endif

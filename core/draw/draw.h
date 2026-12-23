#ifndef JUI_CORE_DRAW_DRAW_H
#define JUI_CORE_DRAW_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "core/host/fonts.h"
#include "render/images/images.h"
#include "render/paint/paint.h"

enum {
    jui_draw_glyph_rounds = 64,
    jui_draw_glyphs_per_round = 16,
    jui_draw_image_band_share = 4,
    jui_draw_picture_cap = 32,
    jui_draw_batch_limit = 64
};

typedef struct {
    struct images_pool pool;
    uint8_t state[images_capacity];
    uint32_t wanted[images_capacity];
    uint32_t wanted_draw[images_capacity];
    uint32_t wanted_count;
    uint32_t wanted_next;
} JuiImages;

typedef struct {
    JuiBytes url;
    uint32_t origin;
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
    JuiImages images;
    struct paint_image pictures[jui_draw_picture_cap];
    uint32_t picture_count;
    uint64_t painted;
} JuiDrawing;

void jui_draw_open(JuiDrawing *drawing, struct text_atlas *atlas);
struct render_surface jui_draw_surface(const JuiEngine *engine, int32_t atlas_side);
bool jui_draw_frame(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity);
uint64_t jui_draw_digest(const JuiEngine *engine);
uint32_t jui_draw_batches(const JuiDrawing *drawing);
bool jui_draw_batch(JuiDrawing *drawing, const JuiEngine *engine, uint32_t batch);
bool jui_draw_image_request(JuiDrawing *drawing, const JuiEngine *engine, JuiImageRequest *request);
bool jui_draw_image_ready(JuiDrawing *drawing, uint32_t origin, uint32_t size, uint32_t loaded);
void draw_images_open(JuiDrawing *drawing);
void draw_images_resolve(JuiDrawing *drawing, const JuiEngine *engine, int32_t scale);
bool jui_draw_settle(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity);

#endif

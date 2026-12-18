#ifndef JUI_QUAD_SCENE_H
#define JUI_QUAD_SCENE_H

#include <stdint.h>

enum {
    scene_width = 1920,
    scene_height = 1080,
    scene_crop_width = 512,
    scene_crop_height = 320,
    scene_atlas_size = 64,
    scene_glyph_cell = 16,
    scene_instance_capacity = 32,
    scene_clear_red = 16,
    scene_clear_green = 16,
    scene_clear_blue = 24
};

typedef struct {
    float rect[4];
    uint32_t fill;
    uint32_t edge;
    float shape[4];
    float atlas_rect[4];
} QuadInstance;

typedef struct {
    float size[2];
    float inverse_size[2];
} QuadViewport;

typedef struct {
    uint16_t column;
    uint16_t row;
    uint8_t rgba[4];
    uint8_t tolerance;
} ScenePixelCheck;

uint32_t scene_build_instances(QuadInstance *instances, uint32_t capacity);
void scene_build_atlas(uint8_t *atlas);
QuadViewport scene_viewport(void);
uint32_t scene_pixel_check_count(void);
ScenePixelCheck scene_pixel_check(uint32_t index);
uint32_t scene_check_crop(const uint8_t *rgba, uint32_t row_stride);
uint64_t scene_crop_digest(const uint8_t *rgba, uint32_t row_stride);

#endif

#include "render/scenes/scenes.h"
#include "render/shade/shade.h"

static const float circle_radius = 20.0f;
static const float field_range = 4.0f;
static const uint32_t texel_bytes = 4;

static uint8_t field_texels[(size_t)scenes_atlas_size * scenes_atlas_size * 4];
static struct render_atlas field_atlas = {field_texels, scenes_atlas_size, scenes_atlas_size};
static bool field_ready;

static uint8_t encoded(float distance) {
    float value = 0.5f + distance / field_range;
    return shade_byte(value);
}

static void fill_texel(uint32_t across, uint32_t down) {
    float centre = (float)scenes_atlas_size * 0.5f;
    float offset_across = (float)across + 0.5f - centre;
    float offset_down = (float)down + 0.5f - centre;
    float inside = circle_radius - __builtin_sqrtf(offset_across * offset_across + offset_down * offset_down);
    uint8_t *texel = &field_texels[((size_t)down * scenes_atlas_size + across) * texel_bytes];
    texel[0] = encoded(inside);
    texel[1] = encoded(inside);
    texel[2] = encoded(inside);
    texel[3] = 255;
}

const struct render_atlas *scenes_atlas(void) {
    if (!field_ready) {
        for (uint32_t down = 0; down < scenes_atlas_size; down++) {
            for (uint32_t across = 0; across < scenes_atlas_size; across++) {
                fill_texel(across, down);
            }
        }
        field_ready = true;
    }
    return &field_atlas;
}

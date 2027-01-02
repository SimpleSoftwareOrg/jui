#ifndef JUI_RENDER_SHADE_SHADE_H
#define JUI_RENDER_SHADE_SHADE_H

#include "render/render.h"

struct shade_point {
    float across;
    float down;
};

__attribute__((warn_unused_result)) int32_t shade_floor(float value);
__attribute__((warn_unused_result)) int32_t shade_ceiling(float value);
__attribute__((warn_unused_result)) uint8_t shade_byte(float unit);
__attribute__((warn_unused_result)) float shade_coverage(float distance);
__attribute__((warn_unused_result)) float shade_exponential(float value);
__attribute__((warn_unused_result)) float shade_error_function(float value);
__attribute__((warn_unused_result)) float shade_rounded_rect_distance(struct shade_point local, struct shade_point half_size,
                                                                      const float *radii);
__attribute__((warn_unused_result)) float shade_shadow_coverage(struct shade_point delta, struct shade_point half_size, float corner,
                                                                float sigma);
__attribute__((warn_unused_result)) float shade_glyph_distance(const struct render_atlas *atlas, struct shade_point texture_point);
void shade_texel(const struct render_atlas *atlas, struct shade_point texture_point, float *colour);
void shade_instance(const struct render_instance *instance, const struct render_atlas *atlas, struct shade_point pixel, float *colour);

#endif

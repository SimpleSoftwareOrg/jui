#ifndef JUI_RENDER_SHADE_SRC_INTERNAL_H
#define JUI_RENDER_SHADE_SRC_INTERNAL_H

#include "render/shade/shade.h"

__attribute__((warn_unused_result)) float shade_unit(uint8_t value);
__attribute__((warn_unused_result)) float shade_mixed(float first, float second, float weight);
void shade_premultiplied(const uint8_t *colour, float scale, float *out);
void shade_segment(const struct render_instance *instance, struct shade_point pixel, float *colour);
void shade_trapezoid(const struct render_instance *instance, struct shade_point pixel, float *colour);
void shade_arc(const struct render_instance *instance, struct shade_point pixel, float *colour);

#endif

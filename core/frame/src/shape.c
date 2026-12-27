#include "context.h"

void context_add_shape(uint32_t kind, JuiRect rect, uint32_t style, ShapeSpan points) {
    JuiDraw *draw = context_new_draw(kind, rect, style);
    if (draw != 0) {
        draw->text_offset = points.first;
        draw->text_length = points.count;
    }
}

uint32_t context_along(SdkSize size, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_width(size) : sdk_height(size);
}

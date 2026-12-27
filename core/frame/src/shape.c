#include "context.h"

void context_add_shape(uint32_t kind, JuiRect rect, uint32_t style, ShapeSpan points) {
    JuiFrame *frame = &context_engine()->frame;
    if (!context_may_draw(rect)) {
        return;
    }
    JuiDraw *draw = &frame->draws[frame->draw_count];
    draw->kind = kind;
    draw->point = rect.point;
    draw->size = rect.size;
    draw->style = style;
    draw->text_offset = points.first;
    draw->text_length = points.count;
    draw->clip = frame->clip[frame->current];
    draw->node = frame->current;
    frame->draw_count++;
}

uint32_t context_along(SdkSize size, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_width(size) : sdk_height(size);
}

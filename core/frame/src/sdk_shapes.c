#include "context.h"

#include "core/frame/refuse.h"

uint32_t sdk_path_point(SdkPoint point) {
    JuiEngine *engine = context_engine();
    if (engine == 0) {
        return sdk_path_none;
    }
    JuiFrame *frame = &engine->frame;
    if (frame->point_count >= jui_point_cap) {
        jui_frame_refuse(frame, jui_limit_points, jui_point_cap, frame->current);
        return sdk_path_none;
    }
    frame->points[frame->point_count] = point;
    return frame->point_count++;
}

static void add_path(uint32_t kind, uint32_t extra, uint32_t colour, ShapeSpan points) {
    const JuiEngine *engine = context_engine();
    if (engine != 0 && points.count > 0 && points.first <= engine->frame.point_count && points.count <= engine->frame.point_count - points.first) {
        context_add_shape(kind, (JuiRect){0, extra}, colour, points);
    }
}

void sdk_stroke(uint32_t first, uint32_t count, uint32_t colour, uint32_t pen) {
    add_path(jui_draw_stroke, pen, colour, (ShapeSpan){first, count});
}

void sdk_fill(uint32_t first, uint32_t count, uint32_t colour) {
    add_path(jui_draw_fill, 0, colour, (ShapeSpan){first, count});
}

void sdk_area(uint32_t first, uint32_t count, uint32_t baseline, uint32_t colour) {
    add_path(jui_draw_area, baseline, colour, (ShapeSpan){first, count});
}

void sdk_arc(SdkPoint centre, uint32_t radii, uint32_t turns, uint32_t colour) {
    JuiRect rect = {centre, radii};
    if (context_engine() != 0) {
        context_add_shape(jui_draw_arc, rect, colour, (ShapeSpan){turns, 0});
    }
}

void sdk_layer(SdkNode node) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    frame->clip[node] = jui_clip_layer;
    frame->inner[node] = jui_clip_layer;
}

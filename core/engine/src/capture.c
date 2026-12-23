#include "parts.h"

bool parts_inside(JuiRect rect, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    return left >= sdk_left(rect.point) && top >= sdk_top(rect.point) && left - sdk_left(rect.point) < sdk_width(rect.size) &&
           top - sdk_top(rect.point) < sdk_height(rect.size);
}

static bool area_holds(const JuiFrame *frame, const JuiDragArea *area, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, area->node, point, &inner);
    (void)seen;
    JuiRect rect = {area->point, area->size};
    return parts_inside(rect, inner);
}

static const JuiDragArea *area_at(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t i = frame->drag_areas.count; i > 0; i--) {
        if (area_holds(frame, &frame->drag_areas.items[i - 1], point)) {
            return &frame->drag_areas.items[i - 1];
        }
    }
    return 0;
}

bool capture_at(const JuiFrame *frame, SdkPoint point) {
    return area_at(frame, point) != 0;
}

static const JuiDragArea *area_of(const JuiFrame *frame, const JuiCapture *capture) {
    for (uint32_t i = frame->drag_areas.count; i > 0; i--) {
        const JuiDragArea *area = &frame->drag_areas.items[i - 1];
        if (area->row == capture->row && area->item == capture->item) {
            return area;
        }
    }
    return 0;
}

bool capture_press(JuiEngine *engine, SdkPoint point) {
    const JuiDragArea *area = area_at(&engine->frame, point);
    bool pressed = area != 0 && area->row == engine->focus.pressed_row && area->item == engine->focus.item;
    JuiCapture capture = {pressed ? area->row : jui_row_none, pressed ? area->item : 0, pressed};
    engine->capture = capture;
    return capture.active;
}

static SdkPoint from_origin(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, node, point, &inner);
    (void)seen;
    SdkPoint origin = frame->point[node];
    uint32_t across = sdk_left(inner) > sdk_left(origin) ? sdk_left(inner) - sdk_left(origin) : 0;
    uint32_t down = sdk_top(inner) > sdk_top(origin) ? sdk_top(inner) - sdk_top(origin) : 0;
    return sdk_point(across, down);
}

bool capture_move(JuiEngine *engine, SdkPoint point) {
    if (!engine->capture.active) {
        return false;
    }
    const JuiDragArea *area = area_of(&engine->frame, &engine->capture);
    if (area != 0) {
        uint32_t handled = parts_event(engine, area->node, sdk_event_drag, from_origin(&engine->frame, area->node, point));
        (void)handled;
    }
    return true;
}

bool capture_over(const JuiEngine *engine, uint32_t node) {
    const JuiDragArea *area = area_at(&engine->frame, engine->drag.mouse);
    return engine->capture.active || (area != 0 && area->node == node);
}

void capture_release(JuiEngine *engine) {
    engine->capture.active = false;
}

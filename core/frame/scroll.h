#ifndef JUI_CORE_FRAME_SCROLL_H
#define JUI_CORE_FRAME_SCROLL_H

#include "core/frame/frame.h"

enum { jui_scroll_bar_least_touch = 44, jui_shift_css = 1, jui_shift_fine = 120 };

typedef struct {
    uint32_t track_start;
    uint32_t track;
    uint32_t start;
    uint32_t length;
    uint32_t edge;
} JuiThumb;

const JuiScroll *jui_frame_scroll_of(const JuiFrame *frame, uint32_t node);
JuiShift jui_frame_shift(const JuiFrame *frame, uint32_t node, bool own, int32_t unit);
int32_t jui_frame_drawn(int32_t fine);
JuiShift jui_frame_content_shift(const JuiFrame *frame, uint32_t node);
JuiShift jui_frame_outer_shift(const JuiFrame *frame, uint32_t node);
JuiShift jui_frame_origin(const JuiFrame *frame, uint32_t node);
uint32_t jui_low_half(uint64_t value);
int32_t jui_signed_part(int64_t value);
uint32_t jui_unsigned_part(int64_t value);
uint32_t jui_unsigned_of(uint64_t value);
bool jui_frame_unseen_raw(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkSize size);
bool jui_frame_shown_rect(const JuiFrame *frame, uint32_t node, JuiRect *rect);
bool jui_frame_content_point(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkPoint *inner);
bool jui_scroll_point(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point, SdkPoint *inner);
JuiPlace jui_frame_place(const JuiFrame *frame, uint32_t node);
bool jui_frame_stands_raw(const JuiFrame *frame, uint32_t node, uint32_t row, uint32_t item);
uint32_t jui_frame_scrolled(const JuiEngine *engine, uint32_t node);
void jui_frame_scroll_to(JuiEngine *engine, uint32_t node, uint32_t offset);
const JuiAnchor *jui_frame_anchor(const JuiEngine *engine, uint32_t node);
void jui_frame_keep_scroll(JuiEngine *engine, uint32_t node, uint32_t offset, const JuiAnchor *anchor);
uint32_t jui_frame_reach(const JuiFrame *frame, uint32_t node, uint32_t axis);
JuiScroll *jui_frame_scroll_add(JuiFrame *frame, uint32_t node, JuiRect rect, uint32_t axis);
void jui_frame_scroll_clamp(JuiEngine *engine, JuiScroll *scroll);
JuiScroll *jui_frame_scroll_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis);
uint32_t jui_frame_bars(const JuiFrame *frame);
const JuiScroll *jui_frame_bar(const JuiFrame *frame, uint32_t index);
JuiScroll *jui_frame_rows(JuiFrame *frame, uint32_t index);
void jui_frame_told_rows(const JuiFrame *frame, uint32_t node, JuiToldRows *told);
const JuiScroll *jui_frame_rows_at(const JuiFrame *frame, JuiPlace place, uint32_t axis);
uint32_t jui_scroll_limit(const JuiScroll *scroll);
bool jui_scroll_thumb(const JuiEngine *engine, const JuiScroll *scroll, JuiThumb *thumb);
uint32_t jui_scroll_bar_room(const JuiEngine *engine);
uint32_t jui_scroll_bar_shown(const JuiEngine *engine, const JuiScroll *scroll, uint64_t time);
bool jui_scroll_bar_fading(const JuiEngine *engine);
uint64_t jui_scroll_bar_wake(const JuiEngine *engine);

static inline bool jui_frame_unseen(const JuiFrame *frame, uint32_t node, JuiRect rect) {
    return jui_frame_unseen_raw(frame, node, rect.point, rect.size);
}

static inline bool jui_frame_stands(const JuiFrame *frame, uint32_t node, JuiPlace place) {
    return jui_frame_stands_raw(frame, node, place.row, place.item);
}

#endif

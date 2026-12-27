#include <string.h>

#include "core/a11y/a11y.h"
#include "core/frame/identity.h"
#include "core/frame/panels.h"
#include "core/host/host.h"
#include "pass.h"

enum {
    word_id = 0,
    word_flags = 4,
    word_left = 5,
    word_top = 6,
    word_width = 7,
    word_height = 8,
    word_name = 9,
    word_value = 10,
    word_description = 11,
    word_bytes = 4,
    rounding = 1,
    no_size = INT32_MAX
};

typedef struct {
    uint32_t node;
    JuiRect rect;
} Entry;

typedef struct {
    uint32_t node;
    uint32_t detail;
} Found;

typedef struct {
    int64_t start;
    int64_t end;
} Extent;

typedef struct {
    Extent across;
    Extent down;
} Area;

static JuiA11yMirror mirror;

static uint32_t word_at(uint32_t offset) {
    uint32_t word = 0;
    memcpy(&word, mirror.bytes + offset, sizeof word);
    return word;
}

static JuiRect box_of(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *own = jui_frame_scroll_of(frame, node);
    return own != 0 && own->rect.point == frame->point[node] ? own->rect : pass_node_rect(frame, node);
}

static Extent extent(int64_t start, int64_t length, int64_t room) {
    int64_t end = start + length < room ? start + length : room;
    return (Extent){start > 0 ? start : 0, end};
}

static Area device_of(const JuiEngine *engine, JuiRect rect, JuiRect view) {
    int64_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    int64_t wide = (int64_t)sdk_width(view.size) * scale / jui_scale_unit;
    int64_t high = (int64_t)sdk_height(view.size) * scale / jui_scale_unit;
    return (Area){extent(sdk_left(rect.point) * scale / jui_scale_unit, sdk_width(rect.size) * scale / jui_scale_unit, wide),
                  extent(sdk_top(rect.point) * scale / jui_scale_unit, sdk_height(rect.size) * scale / jui_scale_unit, high)};
}

static Area told_at(uint32_t offset, Area window) {
    int64_t left = (int32_t)word_at(offset + word_left * word_bytes);
    int64_t top = (int32_t)word_at(offset + word_top * word_bytes);
    return (Area){extent(left, word_at(offset + word_width * word_bytes), window.across.end),
                  extent(top, word_at(offset + word_height * word_bytes), window.down.end)};
}

static bool some(Area area) {
    return area.across.end - area.across.start > rounding && area.down.end - area.down.start > rounding;
}

static int64_t past(Extent told, Extent seen) {
    int64_t before = seen.start - told.start;
    int64_t after = told.end - seen.end;
    return before > after ? before : after;
}

static uint32_t outside(Area told, Area seen) {
    int64_t across = past(told.across, seen.across);
    int64_t down = past(told.down, seen.down);
    int64_t most = across > down ? across : down;
    return some(told) && most > rounding ? (uint32_t)most : 0;
}

static uint32_t wrong(const Pass *pass, uint32_t offset, Entry entry) {
    const JuiFrame *frame = pass->frame;
    JuiRect view = pass_viewport(pass->engine);
    JuiRect moved = jui_frame_is_pane(frame, entry.node) ? pass_shown(frame, entry.node, entry.rect) : pass_outer(frame, entry.node, entry.rect);
    Area seen = device_of(pass->engine, pass_seen(frame, entry.node, moved), view);
    Area told = told_at(offset, device_of(pass->engine, view, view));
    uint32_t over = outside(told, seen);
    return over == 0 && some(seen) && !some(told) ? no_size : over;
}

static Found least(Found found, uint32_t node, uint32_t detail) {
    return found.node == jui_row_none || detail < found.detail ? (Found){node, detail} : found;
}

static bool named(const JuiFrame *frame, uint32_t node, uint32_t identity) {
    return frame->row[node] != jui_row_none && !jui_frame_hidden(frame, node) && jui_frame_identity(frame, node) == identity;
}

static void judge(const Pass *pass, uint32_t offset) {
    const JuiFrame *frame = pass->frame;
    uint32_t identity = word_at(offset + word_id * word_bytes);
    Found found = {jui_row_none, 0};
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        found = named(frame, node, identity) ? least(found, node, wrong(pass, offset, (Entry){node, box_of(frame, node)})) : found;
    }
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *row = &frame->a11y_rows.rows[i];
        Entry entry = {row->node, {row->point, row->size}};
        found = jui_frame_row_identity(frame, row) == identity ? least(found, row->node, wrong(pass, offset, entry)) : found;
    }
    if (found.detail != 0) {
        pass_found(pass, "box_in_view", found.node, found.detail == no_size ? 0 : found.detail);
    }
}

static uint32_t length_at(uint32_t offset) {
    uint32_t words = jui_a11y_node_words + ((word_at(offset + word_flags * word_bytes) & sdk_a11y_positioned) != 0 ? jui_a11y_row_positions : 0);
    uint32_t text = word_at(offset + word_name * word_bytes) + word_at(offset + word_value * word_bytes) +
                    word_at(offset + word_description * word_bytes);
    return (words + (text + word_bytes - 1) / word_bytes) * word_bytes;
}

void rule_boxes(const Pass *pass) {
    if (pass->frame->applied) {
        return;
    }
    jui_a11y_reset(&mirror);
    while (jui_a11y_update(&mirror, pass->engine) > 0) {
        uint32_t offset = word_bytes;
        for (uint32_t left = word_at(0); left > 0; left--) {
            judge(pass, offset);
            offset += length_at(offset);
        }
    }
}

#include "core/frame/motion.h"
#include "core/frame/view.h"
#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum {
    bar_hover_alpha = 0x99,
    bar_pressed_alpha = 0xCC,
    half = 2,
    fraction_bits = 16,
    split_bits = 12,
    split_mask = 0xFFF,
    short_limit = 0xFFFF
};

struct bar_line {
    int32_t along;
    int32_t length;
    int32_t across;
    int32_t thickness;
};

__attribute__((noinline)) static int32_t scaled_shift(int32_t shift, int32_t scale) {
    int32_t scaled = paint_scaled(jui_unsigned_part(shift < 0 ? -(int64_t)shift : shift), scale);
    return shift < 0 ? -scaled : scaled;
}

struct render_area paint_moved(struct render_area area, JuiShift shift, int32_t scale) {
    area.left -= scaled_shift(shift.across, scale);
    area.top -= scaled_shift(shift.down, scale);
    return area;
}

struct render_area paint_clip_of(const struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    JuiView view;
    jui_frame_view(frame, draw->node, draw->clip, &view);
    int32_t left = scaled_shift(view.across.start, target->scale);
    int32_t top = scaled_shift(view.down.start, target->scale);
    struct render_area area = {left, top, scaled_shift(view.across.end, target->scale) - left, scaled_shift(view.down.end, target->scale) - top};
    return area;
}

static uint32_t fraction_of(uint32_t part, uint32_t whole) {
    uint32_t top = part < whole ? part : whole;
    uint32_t bottom = whole;
    while (bottom > short_limit) {
        bottom >>= 1;
        top >>= 1;
    }
    return bottom == 0 ? 0 : (top << fraction_bits) / bottom;
}

static int32_t share(int32_t whole, uint32_t part, uint32_t total) {
    uint32_t value = whole < 0 ? 0 : (uint32_t)whole;
    uint32_t fraction = fraction_of(part, total);
    return (int32_t)(((value >> split_bits) * fraction >> (fraction_bits - split_bits)) + ((value & split_mask) * fraction >> fraction_bits));
}

static int32_t bounded(int32_t value, int32_t least, int32_t most) {
    int32_t floor = least < most ? least : most;
    return value < floor ? floor : (value > most ? most : value);
}

__attribute__((minsize)) static int32_t bar_travel(int32_t span, const struct paint_scroll *scroll, uint32_t room, int32_t scale) {
    uint32_t offset = scroll->offset < room ? scroll->offset : room;
    if (scroll->fine_sub == 0) {
        return share(span, offset, room);
    }
    uint32_t off = offset * render_subpixels;
    int32_t fine = scroll->fine_sub * paint_scale_unit / scale;
    uint32_t limit = room * render_subpixels;
    uint32_t mag = fine < 0 ? (uint32_t)(-fine) : (uint32_t)fine;
    uint32_t part = fine < 0 ? (off > mag ? off - mag : 0) : (off + mag < limit ? off + mag : limit);
    return share(span, part, limit);
}

static struct bar_line bar_line_of(const struct paint_scroll *scroll, struct render_area view, int32_t scale, bool vertical) {
    uint32_t extent = vertical ? sdk_height(scroll->viewport.size) : sdk_width(scroll->viewport.size);
    uint32_t room = scroll->content - extent;
    int32_t inset = paint_scaled(jui_scroll_bar_inset, scale);
    int32_t track = (vertical ? view.height : view.width) - inset * half;
    uint32_t floor = (scroll->variants & paint_bar_touch) != 0 ? jui_scroll_bar_least_touch : jui_scroll_bar_least;
    int32_t length = bounded(share(track, extent, scroll->content), paint_scaled(floor, scale), track);
    int32_t travel = bar_travel(track - length, scroll, room, scale);
    int32_t thin = paint_scaled(jui_host_token(sdk_token_scrollbar_size), scale);
    int32_t thick = paint_scaled(jui_host_token(sdk_token_scrollbar_hover_size), scale);
    uint32_t wide = scroll->variants >> paint_bar_wide_shift;
    int32_t thickness = thin + (int32_t)((uint32_t)(thick - thin) * wide / jui_motion_full);
    int32_t across = vertical ? view.left + view.width : view.top + view.height;
    struct bar_line line = {(vertical ? view.top : view.left) + inset + travel, length, across - inset - thickness, thickness};
    return line;
}

static uint8_t dimmed(uint8_t alpha, uint32_t shown) {
    uint32_t level = shown < jui_scroll_bar_opaque ? shown : jui_scroll_bar_opaque;
    return paint_rgba(alpha * level / jui_scroll_bar_opaque).alpha;
}

static struct render_box_style bar_style(struct render_colour colour, int32_t thickness, uint32_t shown) {
    colour.alpha = dimmed(colour.alpha, shown);
    int32_t radius = thickness / half;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, colour, colour};
    return style;
}

static struct render_colour thumb_colour(uint32_t variants) {
    struct render_colour colour = paint_colour(sdk_token_color_text);
    uint8_t level = paint_bar_alpha;
    if ((variants & sdk_variant_hover) != 0) {
        level = bar_hover_alpha;
    }
    if ((variants & sdk_variant_pressed) != 0) {
        level = bar_pressed_alpha;
    }
    colour.alpha = colour.alpha < level ? colour.alpha : level;
    return colour;
}

static struct render_area placed(struct bar_line line, bool vertical) {
    return vertical ? (struct render_area){line.across, line.along, line.thickness, line.length}
                    : (struct render_area){line.along, line.across, line.length, line.thickness};
}

static bool track(struct paint_target *target, const struct paint_scroll *scroll, struct render_area view, struct bar_line line) {
    struct render_colour colour = paint_colour(sdk_token_color_scrollbar_track);
    if ((scroll->variants & sdk_variant_hover) == 0 || colour.alpha == 0) {
        return true;
    }
    bool vertical = scroll->axis == sdk_axis_vertical;
    int32_t inset = paint_scaled(jui_scroll_bar_inset, target->scale);
    line.along = (vertical ? view.top : view.left) + inset;
    line.length = (vertical ? view.height : view.width) - inset * half;
    struct render_area area = placed(line, vertical);
    struct render_box_style style = bar_style(colour, line.thickness, scroll->shown);
    return render_list_box(target->canvas.list, &area, &style);
}

bool paint_scrollbar(struct paint_target *target, const struct paint_scroll *scroll) {
    bool vertical = scroll->axis == sdk_axis_vertical;
    uint32_t extent = vertical ? sdk_height(scroll->viewport.size) : sdk_width(scroll->viewport.size);
    if (scroll->content <= extent || scroll->shown == 0) {
        return false;
    }
    struct render_area view = paint_moved(paint_area(&scroll->viewport, target->scale), scroll->shift, target->scale);
    struct bar_line line = bar_line_of(scroll, view, target->scale, vertical);
    struct render_area area = placed(line, vertical);
    struct render_box_style style = bar_style(thumb_colour(scroll->variants), line.thickness, scroll->shown);
    return track(target, scroll, view, line) && render_list_box(target->canvas.list, &area, &style);
}

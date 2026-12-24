#include "render/scenes/scenes.h"

typedef bool (*scene_builder)(struct render_list *list);

struct scene_entry {
    const char *title;
    uint32_t width;
    uint32_t height;
    scene_builder build;
};

static const struct render_colour page = {245, 245, 245, 255};
static const struct render_colour white = {255, 255, 255, 255};
static const struct render_colour primary = {22, 119, 255, 255};
static const struct render_colour outline = {217, 217, 217, 255};
static const struct render_colour split = {5, 5, 5, 15};
static const struct render_colour focus_ring = {5, 145, 255, 26};
static const struct render_colour text = {0, 0, 0, 224};
static const struct render_colour shade_soft = {0, 0, 0, 20};
static const struct render_colour shade_deep = {0, 0, 0, 48};

static int32_t pixels(int32_t count) {
    return count * render_subpixels;
}

static struct render_area area_of(int32_t left, int32_t top, int32_t width, int32_t height) {
    struct render_area area = {pixels(left), pixels(top), pixels(width), pixels(height)};
    return area;
}

static bool filled(struct render_list *list, struct render_area area, int32_t radius, struct render_colour colour) {
    struct render_box_style style = {{pixels(radius), pixels(radius), pixels(radius), pixels(radius)}, 0, colour, colour};
    return render_list_box(list, &area, &style);
}

static bool bordered(struct render_list *list, struct render_area area, int32_t radius, struct render_colour border) {
    struct render_box_style style = {{pixels(radius), pixels(radius), pixels(radius), pixels(radius)}, pixels(1), white, border};
    return render_list_box(list, &area, &style);
}

static bool background(struct render_list *list) {
    return filled(list, area_of(0, 0, (int32_t)list->surface.width, (int32_t)list->surface.height), 0, page);
}

static bool button_primary(struct render_list *list) {
    struct render_shadow_style lift = {pixels(6), pixels(1), {5, 145, 255, 26}};
    struct render_area under = area_of(16, 18, 88, 32);
    return background(list) && render_list_shadow(list, &under, &lift) && filled(list, area_of(16, 16, 88, 32), 6, primary);
}

static bool button_default(struct render_list *list) {
    return background(list) && bordered(list, area_of(16, 16, 88, 32), 6, outline);
}

static bool card(struct render_list *list) {
    struct render_shadow_style near = {pixels(8), pixels(1), shade_soft};
    struct render_shadow_style far = {pixels(8), pixels(3), shade_soft};
    struct render_area body = area_of(24, 20, 160, 96);
    struct render_area lower = area_of(24, 22, 160, 96);
    bool done = background(list) && render_list_shadow(list, &lower, &far) && render_list_shadow(list, &body, &near);
    return done && bordered(list, body, 8, (struct render_colour){240, 240, 240, 255});
}

static bool divider(struct render_list *list) {
    bool done = background(list) && filled(list, area_of(8, 8, 184, 40), 0, white);
    return done && filled(list, area_of(16, 24, 168, 1), 0, split);
}

static bool text_field(struct render_list *list) {
    struct render_box_style ring = {{pixels(8), pixels(8), pixels(8), pixels(8)}, 0, focus_ring, focus_ring};
    struct render_area outer = area_of(14, 14, 164, 36);
    bool done = background(list) && bordered(list, area_of(16, 64, 160, 32), 6, outline);
    return done && render_list_box(list, &outer, &ring) && bordered(list, area_of(16, 16, 160, 32), 6, primary);
}

static bool check_box(struct render_list *list) {
    bool done = background(list) && bordered(list, area_of(16, 16, 16, 16), 4, outline);
    return done && filled(list, area_of(48, 16, 16, 16), 4, primary) && filled(list, area_of(53, 20, 6, 8), 1, white);
}

static bool row_column(struct render_list *list) {
    bool done = background(list);
    for (int32_t index = 0; index < 3; index++) {
        done = done && filled(list, area_of(8 + index * 40, 8, 32, 24), 4, primary);
        done = done && bordered(list, area_of(8, 40 + index * 28, 112, 24), 4, outline);
    }
    return done;
}

static bool list_clipped(struct render_list *list) {
    struct render_area window = area_of(8, 8, 120, 80);
    bool done = background(list) && filled(list, window, 0, white);
    render_list_clip(list, &window);
    for (int32_t index = 0; index < 5; index++) {
        done = done && bordered(list, area_of(12, 2 + index * 24, 112, 22), 4, outline);
    }
    render_list_clip(list, NULL);
    return done && filled(list, area_of(8, 92, 120, 1), 0, split);
}

static bool corners(struct render_list *list) {
    struct render_area tab = area_of(12, 12, 96, 40);
    struct render_box_style top = {{pixels(12), pixels(12), 0, 0}, pixels(2), white, primary};
    struct render_area pill = area_of(12, 64, 120, 24);
    struct render_box_style round = {{pixels(40), pixels(40), pixels(40), pixels(40)}, pixels(1), white, outline};
    return background(list) && render_list_box(list, &tab, &top) && render_list_box(list, &pill, &round);
}

static bool shadows(struct render_list *list) {
    struct render_shadow_style soft = {pixels(8), pixels(6), shade_deep};
    struct render_shadow_style tight = {0, pixels(2), shade_deep};
    struct render_area first = area_of(24, 24, 64, 48);
    struct render_area second = area_of(120, 24, 48, 48);
    bool done = background(list) && render_list_shadow(list, &first, &soft) && render_list_shadow(list, &second, &tight);
    return done && filled(list, area_of(24, 24, 64, 48), 8, white) && filled(list, area_of(120, 24, 48, 48), 0, white);
}

static bool field_glyphs(struct render_list *list) {
    struct render_glyph_style small = {{0, 0, scenes_atlas_size, scenes_atlas_size}, pixels(1), text};
    struct render_glyph_style large = {{0, 0, scenes_atlas_size, scenes_atlas_size}, pixels(4), primary};
    struct render_area first = area_of(8, 8, 16, 16);
    struct render_area second = area_of(32, 8, 64, 64);
    return background(list) && render_list_glyph(list, &first, &small) && render_list_glyph(list, &second, &large);
}

static bool fractional(struct render_list *list) {
    struct render_area thin = {pixels(8) + 21, pixels(8) + 40, pixels(60) + 11, pixels(20) + 50};
    struct render_box_style style = {{pixels(5) + 32, pixels(5) + 32, pixels(5) + 32, pixels(5) + 32}, 80, white, primary};
    return background(list) && render_list_box(list, &thin, &style);
}

static bool images(struct render_list *list) {
    struct render_image_style rounded = {0, {0, 0, scenes_atlas_size, scenes_atlas_size}, {pixels(12), pixels(12), pixels(12), pixels(12)}, 255};
    struct render_image_style faded = {0, {8, 8, 48, 48}, {0, 0, 0, 0}, 128};
    struct render_area first = area_of(8, 8, 64, 64);
    struct render_area second = area_of(80, 12, 40, 56);
    return background(list) && filled(list, area_of(76, 8, 48, 32), 0, primary) && render_list_image(list, &first, &rounded) &&
           render_list_image(list, &second, &faded);
}

static struct render_point spot(int32_t left, int32_t top) {
    struct render_point point = {pixels(left), pixels(top)};
    return point;
}

static bool stroked(struct render_list *list, const struct render_point *points, uint32_t count, const struct render_stroke_style *style) {
    struct render_path path = {points, count, false, NULL, {0, 0}};
    return render_list_stroke(list, &path, style);
}

static bool open_strokes(struct render_list *list) {
    const struct render_point zigzag[] = {spot(12, 52), spot(32, 12), spot(52, 52), spot(72, 12)};
    const struct render_point bend[] = {spot(88, 16), spot(120, 48), spot(152, 20), spot(184, 44)};
    const struct render_point flat[] = {spot(12, 72), spot(60, 100), spot(100, 72)};
    struct render_stroke_style miter = {pixels(6), 0, 0, 0, render_cap_butt, render_join_miter, primary};
    struct render_stroke_style round = {pixels(8), 0, 0, 0, render_cap_round, render_join_round, {255, 77, 79, 160}};
    struct render_stroke_style bevel = {pixels(6), 0, 0, 0, render_cap_square, render_join_bevel, {82, 196, 26, 255}};
    return stroked(list, zigzag, 4, &miter) && stroked(list, bend, 4, &round) && stroked(list, flat, 3, &bevel);
}

static bool closed_stroke(struct render_list *list) {
    const struct render_point triangle[] = {spot(124, 92), spot(150, 112), spot(110, 112)};
    struct render_stroke_style closed = {pixels(2), 0, 0, 0, render_cap_butt, render_join_miter, {250, 140, 22, 255}};
    struct render_path loop = {triangle, 3, true, NULL, {0, 0}};
    return render_list_stroke(list, &loop, &closed);
}

static bool strokes(struct render_list *list) {
    const struct render_point dashed[] = {spot(112, 72), spot(188, 72), spot(188, 110)};
    const struct render_point dotted[] = {spot(112, 88), spot(176, 104)};
    const struct render_point hairline[] = {spot(8, 116), spot(104, 108)};
    struct render_stroke_style dashes = {pixels(3), pixels(8), pixels(4), 0, render_cap_butt, render_join_miter, text};
    struct render_stroke_style dots = {pixels(4), 1, pixels(6), pixels(2), render_cap_round, render_join_round, primary};
    struct render_stroke_style thin = {pixels(1), 0, 0, 0, render_cap_butt, render_join_miter, text};
    bool done = background(list) && open_strokes(list) && stroked(list, dashed, 3, &dashes) && stroked(list, dotted, 2, &dots);
    return done && stroked(list, hairline, 2, &thin) && closed_stroke(list);
}

static bool shapes_filled(struct render_list *list) {
    const struct render_point star[] = {spot(40, 8), spot(52, 48), spot(16, 22), spot(64, 22), spot(28, 48)};
    const struct render_point arrow[] = {spot(80, 20), spot(112, 20), spot(112, 8), spot(136, 30), spot(112, 52), spot(112, 40), spot(80, 40)};
    struct render_path star_path = {star, 5, true, NULL, {0, 0}};
    struct render_path arrow_path = {arrow, 7, true, NULL, {0, 0}};
    struct render_paint solid = render_paint_solid(primary);
    struct render_paint sweep = {primary, {255, 77, 79, 255}, spot(80, 0), spot(136, 0)};
    uint32_t sides = render_code_left_side | render_code_right_side;
    struct render_trapezoid slab = {pixels(148), pixels(188), pixels(12) + 20, pixels(24), pixels(44), pixels(52) - 13, sides};
    return render_list_fill(list, &star_path, &solid) && render_list_fill(list, &arrow_path, &sweep) && render_list_trapezoid(list, &slab, &solid);
}

static bool fills(struct render_list *list) {
    const struct render_point series[] = {spot(8, 100), spot(36, 76), spot(64, 88), spot(92, 64), spot(120, 104), spot(148, 112), spot(176, 70), spot(192, 80)};
    struct render_path line = {series, 8, false, NULL, {0, 0}};
    struct render_paint fade = {{22, 119, 255, 200}, {22, 119, 255, 0}, spot(0, 64), spot(0, 116)};
    struct render_stroke_style edge = {pixels(2), 0, 0, 0, render_cap_round, render_join_round, primary};
    bool done = background(list) && shapes_filled(list) && render_list_area(list, &line, pixels(96), &fade);
    return done && render_list_stroke(list, &line, &edge) && filled(list, area_of(8, 96, 184, 1), 0, split);
}

static bool slice(struct render_list *list, struct render_arc_style style, int32_t start, int32_t sweep) {
    style.start = start;
    style.sweep = sweep;
    return render_list_arc(list, &style);
}

static bool arcs(struct render_list *list) {
    struct render_arc_style pie = {spot(44, 44), pixels(36), 0, 0, 0, primary};
    struct render_arc_style donut = {spot(132, 44), pixels(36), pixels(22), 0, 0, {82, 196, 26, 255}};
    struct render_arc_style track = {spot(60, 112), pixels(28), pixels(22), 0, render_turn, outline};
    struct render_arc_style gauge = {spot(60, 112), pixels(28), pixels(22), render_turn * 3 / 8, render_turn * 3 / 4, {250, 140, 22, 255}};
    struct render_arc_style red = {pie.centre, pie.outer, 0, 0, 0, {255, 77, 79, 255}};
    struct render_arc_style orange = {pie.centre, pie.outer, 0, 0, 0, {250, 140, 22, 255}};
    struct render_arc_style rest = {donut.centre, donut.outer, donut.inner, 0, 0, primary};
    bool done = background(list) && slice(list, pie, 0, 22938) && slice(list, red, 22938, 16384) && slice(list, orange, 39322, 26214);
    done = done && slice(list, donut, -16384, 20000) && slice(list, rest, 3616, 45536);
    done = done && render_list_arc(list, &track) && render_list_arc(list, &gauge);
    return done && slice(list, (struct render_arc_style){spot(150, 110), pixels(20), 0, 0, 0, text}, 1000, -700);
}

static bool dialog(struct render_list *list) {
    struct render_area card_area = area_of(40, 30, 120, 80);
    struct render_area inner = area_of(48, 58, 104, 40);
    bool done = render_list_push_layer(list) && render_list_scrim(list, (struct render_colour){0, 0, 0, 115});
    struct render_elevation_style lifted = {pixels(28), pixels(24), shade_deep};
    done = done && render_list_elevation(list, &card_area, &lifted) && filled(list, card_area, 28, white);
    done = done && render_list_push_clip(list, &inner);
    for (int32_t index = 0; index < 3; index++) {
        done = done && bordered(list, area_of(48, 52 + index * 18, 104, 16), 4, outline);
    }
    render_list_pop_clip(list);
    render_list_pop_clip(list);
    return done && list->depth == 1;
}

static bool overlay(struct render_list *list) {
    struct render_area window = area_of(8, 8, 120, 60);
    bool done = background(list) && filled(list, window, 0, white) && render_list_push_clip(list, &window);
    for (int32_t index = 0; index < 4; index++) {
        done = done && bordered(list, area_of(12, 4 + index * 20, 160, 18), 4, outline);
    }
    done = done && dialog(list) && filled(list, area_of(0, 60, 200, 20), 0, primary);
    render_list_pop_clip(list);
    return done && list->depth == 0 && filled(list, area_of(8, 124, 120, 4), 2, split);
}

static bool see_through(struct render_list *list) {
    const struct render_colour none = {0, 0, 0, 0};
    struct render_box_style ring = {{pixels(12), pixels(12), pixels(12), pixels(12)}, pixels(2), none, primary};
    struct render_box_style thick = {{pixels(16), pixels(4), pixels(16), pixels(4)}, pixels(4), {255, 255, 255, 128}, shade_deep};
    struct render_area around = area_of(12, 12, 72, 40);
    struct render_area low = area_of(16, 64, 104, 28);
    bool done = background(list) && bordered(list, area_of(16, 16, 64, 32), 8, shade_soft) && render_list_box(list, &around, &ring);
    return done && bordered(list, area_of(92, 16, 32, 32), 16, shade_deep) && render_list_box(list, &low, &thick);
}

static const struct scene_entry entries[scenes_count] = {
    {"button_primary", 120, 64, button_primary},
    {"button_default", 120, 64, button_default},
    {"card", 208, 144, card},
    {"divider", 200, 56, divider},
    {"text_field", 192, 112, text_field},
    {"check_box", 80, 48, check_box},
    {"row_column", 128, 128, row_column},
    {"list_clipped", 136, 104, list_clipped},
    {"corners", 144, 96, corners},
    {"shadows", 192, 104, shadows},
    {"field_glyphs", 104, 80, field_glyphs},
    {"fractional", 80, 40, fractional},
    {"images", 128, 80, images},
    {"strokes", 200, 120, strokes},
    {"fills", 200, 120, fills},
    {"arcs", 180, 148, arcs},
    {"overlay", 200, 140, overlay},
    {"see_through", 136, 104, see_through},
};

const char *scenes_title(uint32_t name) {
    return name < scenes_count ? entries[name].title : "";
}

struct render_surface scenes_surface(uint32_t name) {
    struct render_surface surface = {0, 0, scenes_atlas_size, scenes_atlas_size};
    if (name < scenes_count) {
        surface.width = entries[name].width;
        surface.height = entries[name].height;
    }
    return surface;
}

bool scenes_build(uint32_t name, struct render_list *list) {
    return name < scenes_count && entries[name].build(list);
}

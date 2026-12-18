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
    struct render_image_style rounded = {{0, 0, scenes_atlas_size, scenes_atlas_size}, {pixels(12), pixels(12), pixels(12), pixels(12)}, 255};
    struct render_image_style faded = {{8, 8, 48, 48}, {0, 0, 0, 0}, 128};
    struct render_area first = area_of(8, 8, 64, 64);
    struct render_area second = area_of(80, 12, 40, 56);
    return background(list) && filled(list, area_of(76, 8, 48, 32), 0, primary) && render_list_image(list, &first, &rounded) &&
           render_list_image(list, &second, &faded);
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

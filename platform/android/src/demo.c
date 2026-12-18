#include <string.h>

#include "internal.h"

enum demo_constants {
    demo_subpixels = 64,
    demo_density_baseline = 160,
    demo_atlas_side = 256,
    demo_glyphs_per_frame = 12,
    demo_margin = 24,
    demo_label_top = 36,
    demo_label_size = 18,
    demo_field_top = 80,
    demo_field_height = 56,
    demo_field_padding = 14,
    demo_text_size = 20,
    demo_corner = 8,
    demo_border = 1,
    demo_marker = 48,
    demo_tail_mask = 0xC0,
    demo_tail_tag = 0x80
};

static const struct render_colour page_colour = {240, 242, 245, 255};
static const struct render_colour field_colour = {255, 255, 255, 255};
static const struct render_colour field_border = {22, 119, 255, 255};
static const struct render_colour ink = {0, 0, 0, 224};
static const struct render_colour preedit_ink = {22, 119, 255, 255};
static const struct render_colour marker_idle = {140, 140, 140, 160};
static const struct render_colour marker_pressed = {22, 119, 255, 200};
static const char *const seed_property = "debug.jui.text";
static const char label_text[] = "JUI \xC2\xB7 Android \xE2\x80\x94 tap and type";

static uint8_t atlas_texels[(size_t)demo_atlas_side * demo_atlas_side * text_atlas_texel_bytes];

struct demo_state {
    struct text_atlas atlas;
    struct render_atlas view;
    uint32_t density;
    uint32_t missing;
    uint32_t progress;
    uint32_t field_length;
    uint32_t preedit_length;
    bool opened;
    uint8_t field[android_field_bytes];
    uint8_t preedit[android_preedit_bytes];
    uint8_t shown[android_field_bytes];
};

static struct demo_state demo;

static void append(const uint8_t *bytes, uint32_t length) {
    if (android_field_bytes - demo.field_length < length) {
        android_note("field full, commit dropped, bytes", length, demo.field_length);
        return;
    }
    memcpy(demo.field + demo.field_length, bytes, length);
    demo.field_length += length;
}

static void ensure_open(void) {
    char seed[android_property_bytes];
    if (demo.opened) {
        return;
    }
    demo.opened = text_atlas_reset(&demo.atlas, atlas_texels, demo_atlas_side);
    demo.view = text_atlas_view(&demo.atlas);
    if (android_property_text(seed_property, seed, sizeof seed)) {
        append((const uint8_t *)seed, (uint32_t)strlen(seed));
    }
}

static int32_t dips(int32_t value) {
    return value * (int32_t)demo.density * demo_subpixels / demo_density_baseline;
}

static struct render_area whole_area(const struct render_list *list) {
    struct render_area whole = {0, 0, (int32_t)list->surface.width * demo_subpixels, (int32_t)list->surface.height * demo_subpixels};
    return whole;
}

static void page(struct render_list *list) {
    struct render_area whole = whole_area(list);
    struct render_box_style style = {{0, 0, 0, 0}, 0, page_colour, page_colour};
    render_list_clip(list, &whole);
    (void)render_list_box(list, &whole, &style);
}

static struct render_area field_area(const struct render_list *list) {
    int32_t width = (int32_t)list->surface.width * demo_subpixels - dips(demo_margin) * 2;
    struct render_area area = {dips(demo_margin), dips(demo_field_top), width > 0 ? width : 0, dips(demo_field_height)};
    return area;
}

static void field_box(struct render_list *list) {
    struct render_area area = field_area(list);
    int32_t corner = dips(demo_corner);
    struct render_box_style style = {{corner, corner, corner, corner}, dips(demo_border), field_colour, field_border};
    (void)render_list_box(list, &area, &style);
}

static int32_t write_text(struct render_list *list, const struct text_style *style, struct text_span span, struct text_pen pen) {
    struct text_canvas canvas = {list, &demo.atlas};
    demo.missing += text_draw(&canvas, style, span, pen);
    return text_width(style, span);
}

static void label(struct render_list *list) {
    struct text_style style = {android_font_medium(), dips(demo_label_size), ink};
    uint32_t length = android_fonts_cover(&demo.atlas, (struct text_span){(const uint8_t *)label_text, sizeof label_text - 1}, demo.shown,
                                          android_field_bytes);
    struct text_pen pen = {dips(demo_margin), dips(demo_label_top) + text_ascent(&style)};
    (void)write_text(list, &style, (struct text_span){demo.shown, length}, pen);
}

static void field_text(struct render_list *list) {
    struct render_area area = field_area(list);
    struct text_style style = {android_font_regular(), dips(demo_text_size), ink};
    struct text_span field = {demo.shown, android_fonts_cover(&demo.atlas, (struct text_span){demo.field, demo.field_length}, demo.shown,
                                                              android_field_bytes)};
    int32_t inner = area.width - dips(demo_field_padding) * 2;
    int32_t width = text_width(&style, field);
    int32_t left = area.left + dips(demo_field_padding) - (width > inner ? width - inner : 0);
    struct text_pen pen = {left, area.top + (area.height - text_line_height(&style)) / 2 + text_ascent(&style)};
    render_list_clip(list, &area);
    pen.left += write_text(list, &style, field, pen);
    struct text_style quiet = {style.font, style.size, preedit_ink};
    struct text_span preedit = {demo.shown, android_fonts_cover(&demo.atlas, (struct text_span){demo.preedit, demo.preedit_length},
                                                                demo.shown, android_field_bytes)};
    (void)write_text(list, &quiet, preedit, pen);
}

static void marker(struct render_list *list, const struct android_touch *touch) {
    int32_t left = (int32_t)(touch->across * (float)demo_subpixels) - demo_marker * demo_subpixels / 2;
    int32_t top = (int32_t)(touch->down * (float)demo_subpixels) - demo_marker * demo_subpixels / 2;
    struct render_area area = {left, top, demo_marker * demo_subpixels, demo_marker * demo_subpixels};
    struct render_colour colour = touch->pressed ? marker_pressed : marker_idle;
    int32_t radius = demo_marker * demo_subpixels / 2;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, colour, colour};
    (void)render_list_box(list, &area, &style);
}

static void paint(struct render_list *list, const struct android_touch *touch) {
    demo.missing = 0;
    page(list);
    field_box(list);
    if (android_fonts_attach(&demo.atlas)) {
        label(list);
        field_text(list);
        struct render_area whole = whole_area(list);
        render_list_clip(list, &whole);
    }
    if (touch->seen) {
        marker(list, touch);
    }
}

void demo_build(struct render_list *list, const struct android_touch *touch, uint32_t density) {
    demo.density = density > 0 ? density : demo_density_baseline;
    ensure_open();
    paint(list, touch);
    demo.progress = 0;
    if (demo.missing > 0) {
        demo.progress = text_atlas_step(&demo.atlas, demo_glyphs_per_frame);
        struct render_surface surface = list->surface;
        render_list_reset(list, list->items, list->capacity, &surface);
        paint(list, touch);
    }
}

static void erase(uint32_t count) {
    if (count == 0) {
        return;
    }
    demo.field_length -= count < demo.field_length ? count : demo.field_length;
    while (demo.field_length > 0 && (demo.field[demo.field_length] & demo_tail_mask) == demo_tail_tag) {
        demo.field_length--;
    }
}

static void recompose(uint32_t first, uint32_t second) {
    uint32_t shift = second > demo.field_length ? second - demo.field_length : 0u;
    uint32_t start = first > shift ? first - shift : 0u;
    uint32_t end = second - shift;
    bool whole = start <= end && end == demo.field_length && end - start <= android_preedit_bytes;
    if (!whole || (start < end && (demo.field[start] & demo_tail_mask) == demo_tail_tag)) {
        return;
    }
    demo.preedit_length = end - start;
    memcpy(demo.preedit, demo.field + start, demo.preedit_length);
    demo.field_length = start;
}

void demo_type(const struct input_text *text) {
    if (text->phase == input_text_commit) {
        append(text->bytes, text->length);
        demo.preedit_length = 0;
    } else if (text->phase == input_text_preedit) {
        demo.preedit_length = text->length < android_preedit_bytes ? text->length : android_preedit_bytes;
        memcpy(demo.preedit, text->bytes, demo.preedit_length);
    } else if (text->phase == input_text_delete_surrounding) {
        erase(text->first);
    } else if (text->phase == input_text_compose_region) {
        recompose(text->first, text->second);
    }
}

bool demo_waiting(void) {
    return demo.missing > 0 && demo.progress > 0;
}

bool demo_dirty(struct render_area *area) {
    return demo.opened && text_atlas_take_dirty(&demo.atlas, area);
}

const struct render_atlas *demo_atlas(void) {
    ensure_open();
    return &demo.view;
}

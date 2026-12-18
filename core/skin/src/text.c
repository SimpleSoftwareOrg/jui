#include "skin.h"

#include "core/host/host.h"

enum {
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    glyph_inset = 1,
    halves = 2,
    quarters = 4
};

static const uint32_t text_colours[sdk_style_count] = {
    [sdk_style_body] = sdk_token_color_text,
    [sdk_style_caption] = sdk_token_color_text_secondary,
    [sdk_style_strong] = sdk_token_color_text,
    [sdk_style_inverse] = sdk_token_color_text_inverse,
    [sdk_style_placeholder] = sdk_token_color_text_placeholder,
    [sdk_style_link] = sdk_token_color_primary,
};

uint32_t skin_text_colour(uint32_t style) {
    return style < sdk_style_count ? text_colours[style] : sdk_token_color_text;
}

static uint32_t code_points(JuiBytes text) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        count += (text.bytes[i] & continuation_mask) != continuation_mark ? 1 : 0;
    }
    return count;
}

static uint32_t font_of(uint32_t style) {
    return jui_host_token(style == sdk_style_caption ? sdk_token_font_size_caption : sdk_token_font_size_body);
}

static bool glyph(struct render_list *list, struct render_area area, struct render_colour colour) {
    struct render_box_style style = {{0, 0, 0, 0}, 0, colour, colour};
    return render_list_box(list, &area, &style);
}

bool skin_text(const JuiEngine *engine, const JuiDraw *draw, struct render_list *list, bool inverse) {
    JuiBytes text = jui_engine_draw_text(engine, draw);
    uint32_t points = code_points(text);
    uint32_t font = font_of(draw->style);
    uint32_t height = sdk_height(draw->size);
    struct render_colour colour = skin_colour(skin_text_colour(inverse ? sdk_style_inverse : draw->style));
    struct render_area area = skin_area(draw->point, draw->size);
    area.top += skin_pixels((height > font ? height - font : 0) / halves + font / quarters);
    area.height = skin_pixels(font / halves);
    int32_t left = area.left;
    bool done = true;
    for (uint32_t i = 0; i < points && done; i++) {
        int32_t start = skin_pixels(jui_host_text_offset(text, draw->style, i));
        int32_t end = skin_pixels(jui_host_text_offset(text, draw->style, i + 1));
        area.left = left + start + skin_pixels(glyph_inset);
        area.width = end - start - skin_pixels(glyph_inset * halves);
        done = start >= skin_pixels(sdk_width(draw->size)) || glyph(list, area, colour);
    }
    return done;
}

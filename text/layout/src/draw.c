#include "internal.h"

enum { half = 2, sign_inset = 8, sign_line = 16 };

static int32_t texel_span(int32_t texels, int32_t size) {
    return texels * size / text_atlas_em_texels;
}

static void draw_glyph(struct text_canvas *canvas, const struct text_style *style, const struct text_atlas_glyph *entry, struct text_pen origin) {
    int32_t size = walk_size(style);
    int32_t left = origin.left + walk_scale(entry->plane_left, size, text_atlas_plane_unit);
    int32_t top = origin.baseline - walk_scale(entry->plane_top, size, text_atlas_plane_unit);
    struct render_area area = {left, top, texel_span(entry->texels.width, size), texel_span(entry->texels.height, size)};
    struct render_glyph_style glyph = {entry->texels, texel_span(text_atlas_range_texels, size), style->colour};
    (void)render_list_glyph(canvas->list, &area, &glyph);
}

static bool visible(const struct text_walk *walk) {
    return walk->glyph != 0 && walk->advance >= 0;
}

static void note_unknown(const struct text_canvas *canvas, const struct text_walk *walk) {
    struct text_unknown *unknown = canvas->unknown;
    if (!walk->unknown || unknown == NULL || walk->style->font->count < text_font_whole) {
        return;
    }
    unknown->owner = unknown->count == 0 ? canvas->owner : unknown->owner;
    if (unknown->count < text_unknown_kept) {
        unknown->signs[unknown->count] = walk->codepoint;
    }
    unknown->count++;
}

static bool draw_sign(struct text_canvas *canvas, const struct text_style *style, const struct text_walk *walk, struct text_pen origin) {
    struct text_atlas_words words = {walk->span.bytes + walk->start, walk->next - walk->start};
    struct render_image_style image = {.opacity = style->colour.alpha};
    int32_t size = walk_size(style);
    int32_t side = walk_sign_side(size);
    int32_t middle = origin.baseline - text_ascent(style) + text_line_height(style) / half;
    struct render_area area = {origin.left, middle - side / half, side, side};
    enum text_atlas_sign_state state = text_atlas_sign(canvas->atlas, words, &image.texels);
    if (state == text_atlas_sign_ready) {
        (void)render_list_image(canvas->list, &area, &image);
        return true;
    }
    struct render_area inner = {area.left + size / sign_inset, area.top + size / sign_inset, size, size};
    struct render_box_style box = {.border_width = size / sign_line, .border = style->colour};
    (void)render_list_box(canvas->list, &inner, &box);
    return state == text_atlas_sign_waiting;
}

static bool draw_letter(struct text_canvas *canvas, const struct text_style *style, const struct text_walk *walk, struct text_pen origin) {
    const struct text_atlas_glyph *entry = text_atlas_lookup(canvas->atlas, style->font->atlas_faces[walk->face], walk->glyph);
    if (entry == NULL || entry->state == text_atlas_waiting) {
        return false;
    }
    if (entry->state == text_atlas_ready) {
        draw_glyph(canvas, style, entry, origin);
    }
    return true;
}

uint32_t text_draw(struct text_canvas *canvas, const struct text_style *style, struct text_span span, struct text_pen pen) {
    uint32_t missing = 0;
    struct text_walk walk;
    walk_open(&walk, style, span);
    while (walk_next(&walk)) {
        struct text_pen origin = {pen.left + walk.pen, pen.baseline};
        if (walk.glyph == walk_sign) {
            walk.unknown = !draw_sign(canvas, style, &walk, origin);
        } else if (visible(&walk)) {
            missing += draw_letter(canvas, style, &walk, origin) ? 0 : 1;
        }
        note_unknown(canvas, &walk);
    }
    return missing;
}

#include "internal.h"

static int32_t texel_span(int32_t texels, int32_t size) {
    return texels * size / text_atlas_em_texels;
}

static void draw_glyph(struct text_canvas *canvas, const struct text_style *style, const struct text_atlas_glyph *entry, struct text_pen origin) {
    int32_t size = walk_size(style);
    int32_t left = origin.left + walk_scale(entry->plane_left, size, text_atlas_plane_unit);
    int32_t top = origin.baseline - walk_scale(entry->plane_top, size, text_atlas_plane_unit);
    struct render_area area = {left, top, texel_span(entry->texels.width, size), texel_span(entry->texels.height, size)};
    struct render_glyph_style glyph = {entry->texels, texel_span(text_atlas_range_texels, size), style->colour};
    render_list_glyph(canvas->list, &area, &glyph);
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

uint32_t text_draw(struct text_canvas *canvas, const struct text_style *style, struct text_span span, struct text_pen pen) {
    uint32_t missing = 0;
    struct text_walk walk;
    walk_open(&walk, style, span);
    while (walk_next(&walk)) {
        note_unknown(canvas, &walk);
        if (!visible(&walk)) {
            continue;
        }
        const struct text_atlas_glyph *entry = text_atlas_lookup(canvas->atlas, style->font->atlas_faces[walk.face], walk.glyph);
        if (entry == NULL || entry->state == text_atlas_waiting) {
            missing++;
        } else if (entry->state == text_atlas_ready) {
            struct text_pen origin = {pen.left + walk.pen, pen.baseline};
            draw_glyph(canvas, style, entry, origin);
        }
    }
    return missing;
}

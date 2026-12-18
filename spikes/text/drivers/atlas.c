#include "atlas.h"

enum { atlas_padding = 1 };

void jui_atlas_start(struct jui_atlas *atlas, unsigned char *pixels)
{
    int index;
    atlas->pixels = pixels;
    atlas->cursor_x = 0;
    atlas->cursor_y = 0;
    atlas->shelf_height = 0;
    atlas->glyph_count = 0;
    for (index = 0; index < jui_atlas_side * jui_atlas_side; index += 1) {
        pixels[index] = 0;
    }
}

int jui_atlas_contains(const struct jui_atlas *atlas, unsigned glyph_id)
{
    int index;
    for (index = 0; index < atlas->glyph_count; index += 1) {
        if (atlas->glyph_ids[index] == glyph_id) {
            return 1;
        }
    }
    return 0;
}

static int open_new_shelf(struct jui_atlas *atlas, int height)
{
    atlas->cursor_x = 0;
    atlas->cursor_y += atlas->shelf_height + atlas_padding;
    atlas->shelf_height = 0;
    return atlas->cursor_y + height <= jui_atlas_side;
}

int jui_atlas_place(struct jui_atlas *atlas, unsigned glyph_id, int width, int height, unsigned char **target)
{
    if (atlas->glyph_count >= jui_atlas_glyph_capacity || width > jui_atlas_side) {
        return 0;
    }
    if (atlas->cursor_x + width > jui_atlas_side && !open_new_shelf(atlas, height)) {
        return 0;
    }
    if (atlas->cursor_y + height > jui_atlas_side) {
        return 0;
    }
    *target = atlas->pixels + atlas->cursor_y * jui_atlas_side + atlas->cursor_x;
    atlas->cursor_x += width + atlas_padding;
    if (height > atlas->shelf_height) {
        atlas->shelf_height = height;
    }
    atlas->glyph_ids[atlas->glyph_count] = (unsigned short)glyph_id;
    atlas->glyph_count += 1;
    return 1;
}

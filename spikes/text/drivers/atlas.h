#pragma once
#ifdef __cplusplus
extern "C" {
#endif
enum { jui_atlas_side = 256, jui_atlas_glyph_capacity = 256 };
struct jui_atlas {
    unsigned char *pixels;
    int cursor_x;
    int cursor_y;
    int shelf_height;
    int glyph_count;
    unsigned short glyph_ids[jui_atlas_glyph_capacity];
};
void jui_atlas_start(struct jui_atlas *atlas, unsigned char *pixels);
int jui_atlas_contains(const struct jui_atlas *atlas, unsigned glyph_id);
int jui_atlas_place(struct jui_atlas *atlas, unsigned glyph_id, int width, int height, unsigned char **target);
#ifdef __cplusplus
}
#endif

#include "arena.h"
#include "atlas.h"
#include "driver.h"
#include "sample.h"
#include <freetype/freetype.h>
#include <freetype/ftadvanc.h>
#include <freetype/ftmodapi.h>

enum { freetype_load_flags = JUI_FREETYPE_LOAD_FLAGS };

struct freetype_run {
    FT_Face face;
    struct jui_atlas atlas;
    long pen_x;
    unsigned previous_glyph;
};

static void *freetype_allocate(FT_Memory memory, long size)
{
    (void)memory;
    return jui_arena_allocate((size_t)size);
}

static void freetype_free(FT_Memory memory, void *block)
{
    (void)memory;
    jui_arena_free(block);
}

static void *freetype_reallocate(FT_Memory memory, long current_size, long new_size, void *block)
{
    (void)memory;
    (void)current_size;
    return jui_arena_reallocate(block, (size_t)new_size);
}

static struct FT_MemoryRec_ freetype_memory = { 0, freetype_allocate, freetype_free, freetype_reallocate };

static void copy_bitmap(const FT_Bitmap *bitmap, unsigned char *target)
{
    unsigned row, column;
    for (row = 0; row < bitmap->rows; row += 1) {
        for (column = 0; column < bitmap->width; column += 1) {
            target[row * jui_atlas_side + column] = bitmap->buffer[(int)row * bitmap->pitch + (int)column];
        }
    }
}

static void rasterise_glyph(struct freetype_run *run, unsigned glyph)
{
    unsigned char *target;
    const FT_Bitmap *bitmap;
    if (FT_Load_Glyph(run->face, glyph, freetype_load_flags | FT_LOAD_RENDER)) {
        return;
    }
    bitmap = &run->face->glyph->bitmap;
    if (bitmap->width == 0 || bitmap->rows == 0) {
        return;
    }
    if (jui_atlas_place(&run->atlas, glyph, (int)bitmap->width, (int)bitmap->rows, &target)) {
        copy_bitmap(bitmap, target);
    }
}

static void advance_pen(struct freetype_run *run, unsigned glyph)
{
    FT_Vector kerning = { 0, 0 };
    FT_Fixed advance = 0;
    if (run->previous_glyph) {
        FT_Get_Kerning(run->face, run->previous_glyph, glyph, FT_KERNING_DEFAULT, &kerning);
    }
    FT_Get_Advance(run->face, glyph, freetype_load_flags, &advance);
    run->pen_x += (advance >> 16) + (kerning.x >> 6);
    run->previous_glyph = glyph;
}

static void place_codepoint(struct freetype_run *run, unsigned codepoint)
{
    unsigned glyph = FT_Get_Char_Index(run->face, codepoint);
    if (!jui_atlas_contains(&run->atlas, glyph)) {
        rasterise_glyph(run, glyph);
    }
    advance_pen(run, glyph);
}

static int shape_sample(struct freetype_run *run)
{
    int offset = 0;
    unsigned codepoint;
    while (offset < jui_sample_length) {
        offset += jui_utf8_decode(jui_sample_text, jui_sample_length, offset, &codepoint);
        place_codepoint(run, codepoint);
    }
    return (int)run->pen_x * 1000 + run->atlas.glyph_count;
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    FT_Library library;
    struct freetype_run run;
    int result = -1;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    if (FT_New_Library(&freetype_memory, &library)) {
        return -1;
    }
    FT_Add_Default_Modules(library);
    if (FT_New_Memory_Face(library, font_data, font_size, 0, &run.face) == 0 &&
        FT_Set_Pixel_Sizes(run.face, 0, (FT_UInt)pixel_height) == 0) {
        run.pen_x = 0;
        run.previous_glyph = 0;
        jui_atlas_start(&run.atlas, atlas_pixels);
        jui_arena_mark_setup();
        result = shape_sample(&run);
        FT_Done_Face(run.face);
    }
    FT_Done_Library(library);
    return result;
}

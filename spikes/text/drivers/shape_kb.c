#include "arena.h"
#include "driver.h"
#include "sample.h"
#include "kb_text_shape.h"

static void kb_allocator(void *data, kbts_allocator_op *operation)
{
    (void)data;
    if (operation->Kind == KBTS_ALLOCATOR_OP_KIND_ALLOCATE) {
        operation->Allocate.Pointer = jui_arena_allocate(operation->Allocate.Size);
    } else {
        jui_arena_free(operation->Free.Pointer);
    }
}

static int sum_advances(kbts_shape_context *context)
{
    kbts_run run;
    kbts_glyph *glyph;
    int pen_x = 0;
    int glyph_count = 0;
    while (kbts_ShapeRun(context, &run)) {
        while (kbts_GlyphIteratorNext(&run.Glyphs, &glyph)) {
            pen_x += glyph->AdvanceX;
            glyph_count += 1;
        }
    }
    return pen_x / 64 + glyph_count;
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    kbts_shape_context *context;
    int result;
    (void)pixel_height;
    (void)atlas_pixels;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    context = kbts_CreateShapeContext(kb_allocator, 0);
    if (!context || !kbts_ShapePushFontFromMemory(context, (void *)font_data, font_size, 0)) {
        return -1;
    }
    jui_arena_mark_setup();
    kbts_ShapeBegin(context, KBTS_DIRECTION_DONT_KNOW, KBTS_LANGUAGE_DONT_KNOW);
    kbts_ShapeUtf8(context, jui_sample_text, jui_sample_length, KBTS_USER_ID_GENERATION_MODE_CODEPOINT_INDEX);
    kbts_ShapeEnd(context);
    result = sum_advances(context);
    kbts_DestroyShapeContext(context);
    return result;
}

#include "stb_config.h"

enum { arena_capacity = 8192, arena_alignment = 8, vertex_fields = 5 };

struct parser_arena {
    unsigned char bytes[arena_capacity];
    size_t top;
};

static struct parser_arena parser_arena;

void *msdf_arena_allocate(void *arena_pointer, size_t size)
{
    struct parser_arena *arena = arena_pointer;
    size_t start = (arena->top + arena_alignment - 1) & ~(size_t)(arena_alignment - 1);
    if (start + size > arena_capacity) {
        return 0;
    }
    arena->top = start + size;
    return arena->bytes + start;
}

static int copy_outline(const stbtt_vertex *vertices, int count, unsigned char *output)
{
    short *fields = (short *)output;
    int i;
    for (i = 0; i < count; i += 1) {
        fields[i * vertex_fields] = vertices[i].type;
        fields[i * vertex_fields + 1] = vertices[i].x;
        fields[i * vertex_fields + 2] = vertices[i].y;
        fields[i * vertex_fields + 3] = vertices[i].cx;
        fields[i * vertex_fields + 4] = vertices[i].cy;
    }
    return count;
}

int jui_text_run(const unsigned char *font_bytes, int codepoint, int next_codepoint, unsigned char *output)
{
    stbtt_fontinfo font;
    stbtt_vertex *vertices;
    int glyph, next, advance, bearing, ascent, descent, gap, count;
    if (!stbtt_InitFont(&font, font_bytes, stbtt_GetFontOffsetForIndex(font_bytes, 0))) {
        return -1;
    }
    font.userdata = &parser_arena;
    parser_arena.top = 0;
    glyph = stbtt_FindGlyphIndex(&font, codepoint);
    next = stbtt_FindGlyphIndex(&font, next_codepoint);
    stbtt_GetGlyphHMetrics(&font, glyph, &advance, &bearing);
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    count = copy_outline(vertices, stbtt_GetGlyphShape(&font, glyph, &vertices), output);
    return advance + stbtt_GetGlyphKernAdvance(&font, glyph, next) + ascent - descent + gap + count;
}

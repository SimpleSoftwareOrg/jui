#define STB_TRUETYPE_IMPLEMENTATION 1
#include "stb_truetype.h"
#include <stdio.h>

enum { font_capacity = 1 << 20, glyph_limit = 4096 };

static unsigned char font_bytes[font_capacity];
static int mapped_glyphs[glyph_limit];

static int collect_mapped(const stbtt_fontinfo *font)
{
    static unsigned char seen[glyph_limit];
    int codepoint, glyph, count = 0;
    for (codepoint = 0; codepoint < 0x10000; codepoint += 1) {
        glyph = stbtt_FindGlyphIndex(font, codepoint);
        if (glyph > 0 && glyph < glyph_limit && !seen[glyph]) {
            seen[glyph] = 1;
            mapped_glyphs[count++] = glyph;
        }
    }
    return count;
}

int main(int argument_count, char **arguments)
{
    stbtt_fontinfo font;
    FILE *file;
    int count, first, second, value;
    if (argument_count != 2 || !(file = fopen(arguments[1], "rb"))) {
        return 2;
    }
    if (fread(font_bytes, 1, font_capacity, file) == 0 || !stbtt_InitFont(&font, font_bytes, 0)) {
        return 2;
    }
    fclose(file);
    count = collect_mapped(&font);
    for (first = 0; first < count; first += 1) {
        for (second = 0; second < count; second += 1) {
            value = stbtt_GetGlyphKernAdvance(&font, mapped_glyphs[first], mapped_glyphs[second]);
            if (value) {
                printf("%d %d %d\n", mapped_glyphs[first], mapped_glyphs[second], value);
            }
        }
    }
    return 0;
}

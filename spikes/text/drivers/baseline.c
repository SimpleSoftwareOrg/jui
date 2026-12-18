#include "arena.h"
#include "atlas.h"
#include "driver.h"
#include "sample.h"

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    struct jui_atlas atlas;
    unsigned char *target;
    unsigned codepoint;
    int offset = 0;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    jui_atlas_start(&atlas, atlas_pixels);
    while (offset < jui_sample_length) {
        offset += jui_utf8_decode(jui_sample_text, jui_sample_length, offset, &codepoint);
        if (!jui_atlas_contains(&atlas, codepoint) && jui_atlas_place(&atlas, codepoint, pixel_height, pixel_height, &target)) {
            target[0] = font_data[codepoint % (unsigned)font_size];
        }
    }
    jui_arena_free(jui_arena_allocate(16));
    return atlas.glyph_count;
}

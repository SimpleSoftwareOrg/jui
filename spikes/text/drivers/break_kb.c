#include "arena.h"
#include "driver.h"
#include "sample.h"
#include "kb_text_shape.h"

struct break_counts {
    int line_breaks;
    int grapheme_breaks;
};

static void drain_breaks(kbts_break_state *state, struct break_counts *counts)
{
    kbts_break found;
    while (kbts_Break(state, &found)) {
        if (found.Flags & KBTS_BREAK_FLAG_LINE_SOFT) {
            counts->line_breaks += 1;
        }
        if (found.Flags & KBTS_BREAK_FLAG_GRAPHEME) {
            counts->grapheme_breaks += 1;
        }
    }
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    kbts_break_state state;
    struct break_counts counts = { 0, 0 };
    int offset = 0;
    int step;
    unsigned codepoint;
    (void)font_data;
    (void)font_size;
    (void)pixel_height;
    (void)atlas_pixels;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    kbts_BreakBegin(&state, KBTS_DIRECTION_DONT_KNOW, KBTS_JAPANESE_LINE_BREAK_STYLE_NORMAL, 0);
    while (offset < jui_sample_length) {
        step = jui_utf8_decode(jui_sample_text, jui_sample_length, offset, &codepoint);
        offset += step;
        kbts_BreakAddCodepoint(&state, (int)codepoint, step, offset >= jui_sample_length);
        drain_breaks(&state, &counts);
    }
    return counts.line_breaks * 1000 + counts.grapheme_breaks;
}

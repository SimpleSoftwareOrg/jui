#include "arena.h"
#include "driver.h"
#include "sample.h"
#include <graphemebreak.h>
#include <linebreak.h>

enum { break_buffer_size = 512 };

static int count_value(const char *breaks, int length, char value)
{
    int index;
    int count = 0;
    for (index = 0; index < length; index += 1) {
        count += breaks[index] == value;
    }
    return count;
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    char line_breaks[break_buffer_size];
    char grapheme_breaks[break_buffer_size];
    const utf8_t *text = (const utf8_t *)jui_sample_text;
    (void)font_data;
    (void)font_size;
    (void)pixel_height;
    (void)atlas_pixels;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    if (jui_sample_length > break_buffer_size) {
        return -1;
    }
    init_linebreak();
    init_graphemebreak();
    set_linebreaks_utf8(text, (size_t)jui_sample_length, "bg", line_breaks);
    set_graphemebreaks_utf8(text, (size_t)jui_sample_length, "bg", grapheme_breaks);
    return count_value(line_breaks, jui_sample_length, LINEBREAK_ALLOWBREAK) * 1000 +
           count_value(grapheme_breaks, jui_sample_length, GRAPHEMEBREAK_BREAK);
}

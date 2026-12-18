#include "arena.h"
#include "driver.h"
#include "sample.h"
#include <hb.h>

static int sum_advances(hb_buffer_t *buffer)
{
    unsigned count = 0;
    unsigned index;
    int pen_x = 0;
    hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer, &count);
    for (index = 0; index < count; index += 1) {
        pen_x += positions[index].x_advance;
    }
    return pen_x / 64 + (int)count;
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    hb_blob_t *blob;
    hb_face_t *face;
    hb_font_t *font;
    hb_buffer_t *buffer;
    int result;
    (void)atlas_pixels;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    blob = hb_blob_create((const char *)font_data, (unsigned)font_size, HB_MEMORY_MODE_READONLY, 0, 0);
    face = hb_face_create(blob, 0);
    font = hb_font_create(face);
    hb_font_set_scale(font, pixel_height * 64, pixel_height * 64);
    buffer = hb_buffer_create();
    jui_arena_mark_setup();
    hb_buffer_add_utf8(buffer, jui_sample_text, jui_sample_length, 0, jui_sample_length);
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(font, buffer, 0, 0);
    result = sum_advances(buffer);
    hb_buffer_destroy(buffer);
    hb_font_destroy(font);
    hb_face_destroy(face);
    hb_blob_destroy(blob);
    return result;
}

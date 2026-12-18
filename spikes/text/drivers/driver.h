#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size);
#ifdef __cplusplus
}
#endif

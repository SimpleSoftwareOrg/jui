#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_FAILURE_STRINGS
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

__attribute__((visibility("default"))) unsigned char *jui_png_decode(const unsigned char *data, int length,
                                                                     int *width, int *height)
{
    int channels;
    return stbi_load_from_memory(data, length, width, height, &channels, 4);
}

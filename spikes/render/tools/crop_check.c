#include <stdint.h>
#include <stdio.h>

#include "quad_scene.h"

enum { crop_bytes = scene_crop_width * scene_crop_height * 4 };

static uint8_t crop_pixels[crop_bytes];

int main(int argc, char **argv) {
    for (int index = 1; index < argc; index++) {
        FILE *file = fopen(argv[index], "rb");
        if (file == NULL) return 2;
        size_t bytes_read = fread(crop_pixels, 1, crop_bytes, file);
        fclose(file);
        if (bytes_read != crop_bytes) return 2;
        uint32_t stride = scene_crop_width * 4;
        uint32_t failures = scene_check_crop(crop_pixels, stride);
        printf("%s: %u/%u checks pass, digest %016llx\n", argv[index], scene_pixel_check_count() - failures,
               scene_pixel_check_count(), (unsigned long long)scene_crop_digest(crop_pixels, stride));
    }
    return 0;
}

#ifndef JUI_SPIKE_FONTS_SDF_H
#define JUI_SPIKE_FONTS_SDF_H

enum { sdf_side_limit = 192 };

struct sdf_tile {
    const unsigned char *coverage;
    int width;
    int height;
    int stride;
    int factor;
    float range;
};

int sdf_build(const struct sdf_tile *tile, unsigned char *field, int field_stride);
int sdf_scratch_bytes(void);

#endif

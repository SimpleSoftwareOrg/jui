#include "render/shade/shade.h"

static const float byte_maximum = 255.0f;
static const uint32_t texel_bytes = 4;
static const float half = 0.5f;
static const float texel_steps = 1024.0f;

static float quantized(float texel) {
    return (float)shade_floor(texel * texel_steps + half) / texel_steps;
}

struct texel_axis {
    uint32_t low;
    uint32_t high;
    float weight;
};

static uint32_t clamped_index(int32_t index, uint32_t size) {
    if (index < 0) {
        return 0;
    }
    return (uint32_t)index >= size ? size - 1 : (uint32_t)index;
}

static struct texel_axis axis_of(float coordinate, uint32_t size) {
    float texel = coordinate * (float)size - half;
    float bound = (float)size + 1.0f;
    texel = quantized(texel < -1.0f ? -1.0f : (texel > bound ? bound : texel));
    int32_t low = shade_floor(texel);
    struct texel_axis axis = {clamped_index(low, size), clamped_index(low + 1, size), texel - (float)low};
    return axis;
}

static float channel(const struct render_atlas *atlas, uint32_t across, uint32_t down, uint32_t index) {
    return (float)atlas->texels[((size_t)down * atlas->width + across) * texel_bytes + index] / byte_maximum;
}

static float mixed(float first, float second, float weight) {
    return first * (1.0f - weight) + second * weight;
}

static float filtered(const struct render_atlas *atlas, struct texel_axis across, struct texel_axis down, uint32_t index) {
    float top = mixed(channel(atlas, across.low, down.low, index), channel(atlas, across.high, down.low, index), across.weight);
    float bottom = mixed(channel(atlas, across.low, down.high, index), channel(atlas, across.high, down.high, index), across.weight);
    return mixed(top, bottom, down.weight);
}

static float median_of_three(float red, float green, float blue) {
    float low = red < green ? red : green;
    float high = red < green ? green : red;
    float upper = high < blue ? high : blue;
    return low > upper ? low : upper;
}

static bool usable(const struct render_atlas *atlas) {
    return atlas != NULL && atlas->texels != NULL && atlas->width > 0 && atlas->height > 0;
}

void shade_texel(const struct render_atlas *atlas, struct shade_point texture_point, float *colour) {
    for (uint32_t index = 0; index < texel_bytes; index++) {
        colour[index] = 0.0f;
    }
    if (!usable(atlas)) {
        return;
    }
    struct texel_axis across = axis_of(texture_point.across, atlas->width);
    struct texel_axis down = axis_of(texture_point.down, atlas->height);
    for (uint32_t index = 0; index < texel_bytes; index++) {
        colour[index] = filtered(atlas, across, down, index);
    }
}

float shade_glyph_distance(const struct render_atlas *atlas, struct shade_point texture_point) {
    if (!usable(atlas)) {
        return 0.0f;
    }
    struct texel_axis across = axis_of(texture_point.across, atlas->width);
    struct texel_axis down = axis_of(texture_point.down, atlas->height);
    return median_of_three(filtered(atlas, across, down, render_red), filtered(atlas, across, down, render_green), filtered(atlas, across, down, render_blue));
}

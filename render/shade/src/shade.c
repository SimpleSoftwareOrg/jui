#include "render/shade/src/internal.h"

enum shade_corner { corner_top_left = 0, corner_top_right = 1, corner_bottom_right = 2, corner_bottom_left = 3 };

static const float square_root_of_two = 1.4142135623730951f;
static const float square_root_of_two_pi = 2.5066282746310002f;
static const float shadow_reach = 3.0f;
static const float byte_maximum = 255.0f;
static const float half = 0.5f;
static const float node_inner = 0.405845151f;
static const float node_between = 0.741531186f;
static const float node_outer = 0.949107912f;
static const float weight_centre = 0.417959184f;
static const float weight_inner = 0.381830051f;
static const float weight_between = 0.279705391f;
static const float weight_outer = 0.129484966f;

static float larger(float first, float second) {
    return first > second ? first : second;
}

static float smaller(float first, float second) {
    return first < second ? first : second;
}

static float absolute(float value) {
    return value < 0.0f ? -value : value;
}

static float square_root(float value) {
    return __builtin_sqrtf(value);
}

static float corner_radius(struct shade_point local, const float *radii) {
    if (local.across >= 0.0f) {
        return local.down >= 0.0f ? radii[corner_bottom_right] : radii[corner_top_right];
    }
    return local.down >= 0.0f ? radii[corner_bottom_left] : radii[corner_top_left];
}

float shade_rounded_rect_distance(struct shade_point local, struct shade_point half_size, const float *radii) {
    float radius = corner_radius(local, radii);
    float offset_across = absolute(local.across) - half_size.across + radius;
    float offset_down = absolute(local.down) - half_size.down + radius;
    float outside_across = larger(offset_across, 0.0f);
    float outside_down = larger(offset_down, 0.0f);
    float outside = square_root(outside_across * outside_across + outside_down * outside_down);
    return smaller(larger(offset_across, offset_down), 0.0f) + outside - radius;
}

static float gauss_span(float low, float high, float sigma) {
    float scale = 1.0f / (sigma * square_root_of_two);
    return half * (shade_error_function(high * scale) - shade_error_function(low * scale));
}

static float rounded_half_width(float offset_down, struct shade_point half_size, float corner) {
    float radius = smaller(corner, smaller(half_size.across, half_size.down));
    float into_corner = absolute(offset_down) - (half_size.down - radius);
    if (into_corner <= 0.0f) {
        return half_size.across;
    }
    if (into_corner >= radius) {
        return 0.0f;
    }
    return half_size.across - radius + square_root(larger(radius * radius - into_corner * into_corner, 0.0f));
}

struct shadow_shape {
    struct shade_point delta;
    struct shade_point half_size;
    float corner;
    float sigma;
};

static float shadow_sample(const struct shadow_shape *shape, float sample_down) {
    float half_width = rounded_half_width(sample_down, shape->half_size, shape->corner);
    if (half_width <= 0.0f) {
        return 0.0f;
    }
    float span = gauss_span(-half_width - shape->delta.across, half_width - shape->delta.across, shape->sigma);
    float normalised = (shape->delta.down - sample_down) / shape->sigma;
    return span * shade_exponential(-half * normalised * normalised) / (shape->sigma * square_root_of_two_pi);
}

static float shadow_pair(const struct shadow_shape *shape, float middle, float step) {
    return shadow_sample(shape, middle - step) + shadow_sample(shape, middle + step);
}

float shade_shadow_coverage(struct shade_point delta, struct shade_point half_size, float corner, float sigma) {
    struct shadow_shape shape = {delta, half_size, corner, sigma};
    float low = larger(-half_size.down, delta.down - shadow_reach * sigma);
    float high = smaller(half_size.down, delta.down + shadow_reach * sigma);
    if (high <= low) {
        return 0.0f;
    }
    float middle = (low + high) * half;
    float extent = (high - low) * half;
    float centre = shadow_sample(&shape, middle);
    float inner = shadow_pair(&shape, middle, node_inner * extent);
    float between = shadow_pair(&shape, middle, node_between * extent);
    float outer = shadow_pair(&shape, middle, node_outer * extent);
    float total = centre * weight_centre + inner * weight_inner + between * weight_between + outer * weight_outer;
    return smaller(larger(total * extent, 0.0f), 1.0f);
}

float shade_unit(uint8_t value) {
    return (float)value / byte_maximum;
}

static float unit_of(uint8_t value) {
    return shade_unit(value);
}

float shade_mixed(float first, float second, float weight) {
    return first * (1.0f - weight) + second * weight;
}

static float mixed(float first, float second, float weight) {
    return shade_mixed(first, second, weight);
}

void shade_premultiplied(const uint8_t *colour, float scale, float *out) {
    float alpha = unit_of(colour[render_alpha]);
    for (uint32_t index = 0; index < render_colour_channels; index++) {
        out[index] = unit_of(colour[index]) * alpha * scale;
    }
    out[render_alpha] = alpha * scale;
}

static float box_distance(const struct render_instance *instance, struct shade_point pixel) {
    struct shade_point half_size = {instance->rect[render_width] * half, instance->rect[render_height] * half};
    struct shade_point local = {pixel.across - instance->rect[render_left] - half_size.across, pixel.down - instance->rect[render_top] - half_size.down};
    float distance = shade_rounded_rect_distance(local, half_size, instance->radii);
    if (instance->extra[render_right] > 0.0f) {
        float across = pixel.across - instance->extra[render_left];
        float down = pixel.down - instance->extra[render_top];
        distance = larger(distance, square_root(across * across + down * down) - instance->extra[render_right]);
    }
    return distance;
}

static void box_colour(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    float distance = box_distance(instance, pixel);
    float inner = shade_coverage(distance + instance->params[render_param_border]);
    float outer = shade_coverage(distance);
    float edge[render_colour_size];
    float fill[render_colour_size];
    shade_premultiplied(instance->edge, outer, edge);
    shade_premultiplied(instance->fill, outer, fill);
    for (uint32_t index = 0; index < render_colour_size; index++) {
        colour[index] = mixed(edge[index], fill[index], inner);
    }
}

static void shadow_colour(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    struct shade_point half_size = {instance->extra[render_width] * half, instance->extra[render_height] * half};
    struct shade_point delta = {pixel.across - instance->extra[render_left] - half_size.across, pixel.down - instance->extra[render_top] - half_size.down};
    shade_premultiplied(instance->fill, shade_shadow_coverage(delta, half_size, instance->radii[0], instance->params[render_param_scale]), colour);
}

static struct shade_point texture_point_of(const struct render_instance *instance, struct shade_point pixel) {
    float fraction_across = (pixel.across - instance->rect[render_left]) / instance->rect[render_width];
    float fraction_down = (pixel.down - instance->rect[render_top]) / instance->rect[render_height];
    const float *extra = instance->extra;
    struct shade_point texture_point = {mixed(extra[render_left], extra[render_right], fraction_across),
                                        mixed(extra[render_top], extra[render_bottom], fraction_down)};
    return texture_point;
}

static void image_colour(const struct render_instance *instance, const struct render_atlas *atlas, struct shade_point pixel, float *colour) {
    struct shade_point half_size = {instance->rect[render_width] * half, instance->rect[render_height] * half};
    struct shade_point local = {pixel.across - instance->rect[render_left] - half_size.across, pixel.down - instance->rect[render_top] - half_size.down};
    float scale = unit_of(instance->fill[render_alpha]) * shade_coverage(shade_rounded_rect_distance(local, half_size, instance->radii));
    shade_texel(atlas, texture_point_of(instance, pixel), colour);
    for (uint32_t index = 0; index < render_colour_size; index++) {
        colour[index] *= scale;
    }
}

static void glyph_colour(const struct render_instance *instance, const struct render_atlas *atlas, struct shade_point pixel, float *colour) {
    float distance = shade_glyph_distance(atlas, texture_point_of(instance, pixel));
    float value = (distance - half) * instance->params[render_param_scale] + half;
    shade_premultiplied(instance->fill, smaller(larger(value, 0.0f), 1.0f), colour);
}

static void shade_shape(const struct render_instance *instance, struct shade_point pixel, float *colour) {
    float kind = instance->params[render_param_kind];
    if (kind > (float)render_kind_arc - half) {
        shade_arc(instance, pixel, colour);
    } else if (kind > (float)render_kind_trapezoid - half) {
        shade_trapezoid(instance, pixel, colour);
    } else {
        shade_segment(instance, pixel, colour);
    }
}

static bool inside_clip(const struct render_instance *instance, struct shade_point pixel) {
    const float *clip = instance->clip;
    return pixel.across >= clip[render_left] && pixel.down >= clip[render_top] && pixel.across < clip[render_right] && pixel.down < clip[render_bottom];
}

void shade_instance(const struct render_instance *instance, const struct render_atlas *atlas, struct shade_point pixel, float *colour) {
    for (uint32_t index = 0; index < render_colour_size; index++) {
        colour[index] = 0.0f;
    }
    if (!inside_clip(instance, pixel)) {
        return;
    }
    float kind = instance->params[render_param_kind];
    if (kind > (float)render_kind_segment - half) {
        shade_shape(instance, pixel, colour);
    } else if (kind > (float)render_kind_image - half) {
        image_colour(instance, atlas, pixel, colour);
    } else if (instance->params[render_param_kind] > (float)render_kind_glyph - half) {
        glyph_colour(instance, atlas, pixel, colour);
    } else if (instance->params[render_param_kind] > (float)render_kind_shadow - half) {
        shadow_colour(instance, pixel, colour);
    } else {
        box_colour(instance, pixel, colour);
    }
}

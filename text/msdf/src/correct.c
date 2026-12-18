#include "internal.h"

static const double protection_tolerance = 1.001;

static float edge_distance(float value) {
    return __builtin_fabsf(value - field_half);
}

static float mix_float(float from, float target, float weight) {
    return from * (1.0f - weight) + target * weight;
}

static bool edge_in_channel(const float *near, const float *far, int32_t channel) {
    float weight = (near[channel] - field_half) / (near[channel] - far[channel]);
    if (!(weight > 0.0f && weight < 1.0f)) {
        return false;
    }
    float mixed[msdf_channels];
    for (int32_t index = 0; index < msdf_channels; index++) {
        mixed[index] = mix_float(near[index], far[index], weight);
    }
    return median_of(mixed[channel_red], mixed[channel_green], mixed[channel_blue]) == mixed[channel];
}

static void protect_pair(struct msdf_tile *tile, int32_t first_index, int32_t second_index) {
    const float *first = tile->field + first_index * msdf_channels;
    const float *second = tile->field + second_index * msdf_channels;
    float first_median = median_texel(first);
    float second_median = median_texel(second);
    float radius = (float)(protection_tolerance * (1.0 / tile->range));
    if (!(edge_distance(first_median) + edge_distance(second_median) < radius)) {
        return;
    }
    bool first_hits = false;
    bool second_hits = false;
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        if (edge_in_channel(first, second, channel)) {
            first_hits = first_hits || first[channel] != first_median;
            second_hits = second_hits || second[channel] != second_median;
        }
    }
    bit_put(tile->guarded, first_index, bit_get(tile->guarded, first_index) || first_hits);
    bit_put(tile->guarded, second_index, bit_get(tile->guarded, second_index) || second_hits);
}

static void protect_texel_edges(struct msdf_tile *tile, int32_t column, int32_t row) {
    int32_t width = tile->width;
    int32_t index = row * width + column;
    bool more_columns = column < width - 1;
    bool more_rows = row < tile->height - 1;
    if (more_columns) {
        protect_pair(tile, index, index + 1);
    }
    if (more_rows) {
        protect_pair(tile, index, index + width);
    }
    if (more_columns && more_rows) {
        protect_pair(tile, index, index + width + 1);
        protect_pair(tile, index + 1, index + width);
    }
}

static void protect_edges(struct msdf_tile *tile) {
    for (int32_t row = 0; row < tile->height; row++) {
        for (int32_t column = 0; column < tile->width; column++) {
            protect_texel_edges(tile, column, row);
        }
    }
}

static void protect_texel(struct msdf_tile *tile, int32_t column, int32_t row) {
    if (column >= 0 && row >= 0 && column < tile->width && row < tile->height) {
        bit_put(tile->guarded, row * tile->width + column, true);
    }
}

static void protect_corners(const struct msdf_shape *shape, struct msdf_tile *tile) {
    for (int32_t index = 0; index < shape->segment_count; index++) {
        const struct msdf_segment *segment = &shape->segments[index];
        int32_t common = shape->segments[segment->previous].colour & segment->colour;
        if ((common & (common - 1)) != 0) {
            continue;
        }
        int32_t left = msdf_whole(segment->points[point_first].horizontal - unit_half);
        int32_t bottom = msdf_whole(segment->points[point_first].vertical - unit_half);
        protect_texel(tile, left, bottom);
        protect_texel(tile, left + 1, bottom);
        protect_texel(tile, left, bottom + 1);
        protect_texel(tile, left + 1, bottom + 1);
    }
}

static void mark_all(struct msdf_tile *tile, bool guarded) {
    if (!guarded) {
        bits_clear(tile->flagged);
        bits_clear(tile->guarded);
        return;
    }
    for (int32_t index = 0; index < tile->width * tile->height; index++) {
        bit_put(tile->guarded, index, true);
    }
}

static void apply_errors(struct msdf_tile *tile) {
    for (int32_t index = 0; index < tile->width * tile->height; index++) {
        if (bit_get(tile->flagged, index)) {
            float *texel = tile->field + index * msdf_channels;
            float median = median_texel(texel);
            texel[channel_red] = median;
            texel[channel_green] = median;
            texel[channel_blue] = median;
        }
    }
}

static int32_t clamped_index(double value, int32_t limit) {
    int32_t index = value > 0.0 ? msdf_whole(value) : 0;
    return index < limit - 1 ? index : limit - 1;
}

static double mix_double(double from, double target, double weight) {
    return from * (1.0 - weight) + target * weight;
}

void msdf_bilinear_sample(const struct msdf_tile *tile, struct msdf_point point, float sample[msdf_channels]) {
    double left = msdf_floor(point.horizontal - unit_half);
    double bottom = msdf_floor(point.vertical - unit_half);
    double weight_x = point.horizontal - left - unit_half;
    double weight_y = point.vertical - bottom - unit_half;
    int32_t low_column = clamped_index(left, tile->width);
    int32_t high_column = clamped_index(left + 1.0, tile->width);
    const float *lower = tile->field + clamped_index(bottom, tile->height) * tile->width * msdf_channels;
    const float *upper = tile->field + clamped_index(bottom + 1.0, tile->height) * tile->width * msdf_channels;
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        double below = mix_double(lower[low_column * msdf_channels + channel], lower[high_column * msdf_channels + channel], weight_x);
        double above = mix_double(upper[low_column * msdf_channels + channel], upper[high_column * msdf_channels + channel], weight_x);
        sample[channel] = (float)mix_double(below, above, weight_y);
    }
}

void msdf_correct_errors(const struct msdf_shape *shape, struct msdf_tile *tile) {
    mark_all(tile, false);
    protect_corners(shape, tile);
    protect_edges(tile);
    msdf_find_errors(shape, tile, false);
    mark_all(tile, true);
    msdf_find_errors(shape, tile, true);
    apply_errors(tile);
}

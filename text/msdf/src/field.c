#include "internal.h"

enum { line_kinds = 2 };

static const double linear_bend_limit = 333333.3333333333;
static const float byte_scale = 255.0f;
static const uint8_t byte_values[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
    144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
    160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175,
    176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
    192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
    208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239,
    240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

static int32_t colour_class(int32_t colour) {
    if (colour == colour_white) {
        return class_white;
    }
    if (colour == colour_yellow) {
        return class_yellow;
    }
    return colour == colour_cyan ? class_cyan : class_other;
}

static void bound_segment(struct msdf_segment *segment) {
    segment->low = segment->points[point_first];
    segment->high = segment->points[point_first];
    for (int32_t index = 1; index <= segment->order; index++) {
        struct msdf_point point = segment->points[index];
        segment->low.horizontal = point.horizontal < segment->low.horizontal ? point.horizontal : segment->low.horizontal;
        segment->low.vertical = point.vertical < segment->low.vertical ? point.vertical : segment->low.vertical;
        segment->high.horizontal = point.horizontal > segment->high.horizontal ? point.horizontal : segment->high.horizontal;
        segment->high.vertical = point.vertical > segment->high.vertical ? point.vertical : segment->high.vertical;
    }
}

static void prepare_segment(struct msdf_segment *segment) {
    bound_segment(segment);
    if (segment->order == order_line) {
        segment->linear = true;
        segment->offset = point_sub(segment->points[point_second], segment->points[point_first]);
        return;
    }
    struct msdf_point lead = point_sub(segment->points[point_second], segment->points[point_first]);
    struct msdf_point doubled = point_scale(segment->points[point_second], unit_twice);
    struct msdf_point bend = point_add(point_sub(segment->points[point_third], doubled), segment->points[point_first]);
    segment->linear = __builtin_fabs(point_dot(lead, bend) / point_dot(bend, bend)) > linear_bend_limit;
    segment->offset = point_sub(segment->points[point_third], segment->points[point_first]);
}

static int32_t order_class(const struct msdf_shape *shape, struct msdf_tile *tile, int32_t colour, int32_t count) {
    for (int32_t kind = line_kinds - 1; kind >= 0; kind--) {
        for (int32_t index = 0; index < shape->segment_count; index++) {
            const struct msdf_segment *segment = &shape->segments[index];
            if (colour_class(segment->colour) == colour && (segment->linear ? 1 : 0) == kind) {
                tile->order[count] = index;
                count++;
            }
        }
    }
    return count;
}

static void order_segments(struct msdf_shape *shape, struct msdf_tile *tile) {
    for (int32_t index = 0; index < shape->segment_count; index++) {
        prepare_segment(&shape->segments[index]);
    }
    int32_t count = 0;
    for (int32_t colour = 0; colour < msdf_colour_classes; colour++) {
        count = order_class(shape, tile, colour, count);
        tile->class_ends[colour] = count;
    }
}

static float field_value(double distance, double range) {
    return (float)clamp_unit(distance / range + unit_half);
}

static void sample_field(const struct msdf_shape *shape, struct msdf_tile *tile) {
    struct msdf_hit hits[hit_count];
    for (int32_t row = 0; row < tile->height; row++) {
        for (int32_t column = 0; column < tile->width; column++) {
            float *texel = tile->field + (row * tile->width + column) * msdf_channels;
            struct msdf_point centre = point_make((double)column + unit_half, (double)row + unit_half);
            msdf_channel_hits(shape, tile, centre, hits);
            for (int32_t channel = 0; channel < msdf_channels; channel++) {
                texel[channel] = field_value(msdf_pseudo_distance(shape, &hits[channel], centre), tile->range);
            }
        }
    }
}

static bool is_filled(const struct msdf_tile *tile, double column) {
    int32_t total = 0;
    for (int32_t index = 0; index < tile->crossing_count; index++) {
        total += tile->crossing_columns[index] <= column ? tile->crossing_steps[index] : 0;
    }
    return total != 0;
}

static void invert_texel(float *texel) {
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        texel[channel] = 1.0f - texel[channel];
    }
}

static bool match_row(const struct msdf_shape *shape, struct msdf_tile *tile, int32_t row) {
    int32_t first = row * tile->width;
    bool ambiguous = false;
    msdf_row_crossings(shape, tile, (double)row + unit_half);
    for (int32_t column = 0; column < tile->width; column++) {
        float *texel = tile->field + (row * tile->width + column) * msdf_channels;
        bool filled = is_filled(tile, (double)column + unit_half);
        float median = median_texel(texel);
        bool flipped = median != field_half && (median > field_half) != filled;
        ambiguous = ambiguous || median == field_half;
        bit_put(tile->decided, first + column, median != field_half);
        bit_put(tile->inverted, first + column, flipped);
        if (flipped) {
            invert_texel(texel);
        }
    }
    return ambiguous;
}

static int32_t vote_of(const struct msdf_tile *tile, int32_t index) {
    if (!bit_get(tile->decided, index)) {
        return 0;
    }
    return bit_get(tile->inverted, index) ? -1 : 1;
}

static int32_t neighbour_votes(const struct msdf_tile *tile, int32_t column, int32_t row) {
    int32_t index = row * tile->width + column;
    int32_t votes = 0;
    votes += column > 0 ? vote_of(tile, index - 1) : 0;
    votes += column < tile->width - 1 ? vote_of(tile, index + 1) : 0;
    votes += row > 0 ? vote_of(tile, index - tile->width) : 0;
    votes += row < tile->height - 1 ? vote_of(tile, index + tile->width) : 0;
    return votes;
}

static void resolve_ambiguous(struct msdf_tile *tile) {
    for (int32_t row = 0; row < tile->height; row++) {
        for (int32_t column = 0; column < tile->width; column++) {
            if (!bit_get(tile->decided, row * tile->width + column) && neighbour_votes(tile, column, row) < 0) {
                invert_texel(tile->field + (row * tile->width + column) * msdf_channels);
            }
        }
    }
}

static void correct_sign(const struct msdf_shape *shape, struct msdf_tile *tile) {
    bool ambiguous = false;
    for (int32_t row = 0; row < tile->height; row++) {
        ambiguous = match_row(shape, tile, row) || ambiguous;
    }
    if (ambiguous) {
        resolve_ambiguous(tile);
    }
}

static uint8_t quantised(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    float bounded = value > 1.0f ? 1.0f : value;
    return byte_values[(size_t)msdf_whole((double)(bounded * byte_scale + field_half))];
}

static void write_pixels(const struct msdf_tile *tile, uint8_t *pixels, int32_t stride) {
    for (int32_t row = 0; row < tile->height; row++) {
        const float *texel = tile->field + (tile->height - 1 - row) * tile->width * msdf_channels;
        uint8_t *target = pixels + row * stride;
        for (int32_t index = 0; index < tile->width * msdf_channels; index++) {
            target[index] = quantised(texel[index]);
        }
    }
}

bool msdf_generate(struct msdf_shape *shape, struct msdf_tile *tile, uint8_t *pixels, int32_t stride) {
    if (shape->overflow || tile->width * tile->height > msdf_texel_capacity || tile->width < 1 || tile->height < 1) {
        return false;
    }
    order_segments(shape, tile);
    sample_field(shape, tile);
    msdf_correct_errors(shape, tile);
    correct_sign(shape, tile);
    write_pixels(tile, pixels, stride);
    return true;
}

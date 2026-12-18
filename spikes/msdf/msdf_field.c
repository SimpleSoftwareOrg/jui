#include "msdf_internal.h"

enum { colour_classes = 4, kinds = 2 };

static const double linear_bend_limit = 1000000.0 / 3.0;

static int colour_class(int colour)
{
    switch (colour) {
    case colour_white:
        return 0;
    case colour_yellow:
        return 1;
    case colour_cyan:
        return 2;
    default:
        return 3;
    }
}

static void bound_segment(struct msdf_segment *segment)
{
    int i;
    segment->low = segment->points[0];
    segment->high = segment->points[0];
    for (i = 1; i <= segment->order; i += 1) {
        segment->low.horizontal = segment->points[i].horizontal < segment->low.horizontal ? segment->points[i].horizontal : segment->low.horizontal;
        segment->low.vertical = segment->points[i].vertical < segment->low.vertical ? segment->points[i].vertical : segment->low.vertical;
        segment->high.horizontal = segment->points[i].horizontal > segment->high.horizontal ? segment->points[i].horizontal : segment->high.horizontal;
        segment->high.vertical = segment->points[i].vertical > segment->high.vertical ? segment->points[i].vertical : segment->high.vertical;
    }
}

static void prepare_segment(struct msdf_segment *segment)
{
    struct msdf_point lead, bend;
    bound_segment(segment);
    if (segment->order == 1) {
        segment->linear = 1;
        segment->offset = point_sub(segment->points[1], segment->points[0]);
        return;
    }
    lead = point_sub(segment->points[1], segment->points[0]);
    bend = point_add(point_sub(segment->points[2], point_scale(segment->points[1], 2.0)), segment->points[0]);
    segment->linear = __builtin_fabs(point_dot(lead, bend) / point_dot(bend, bend)) > linear_bend_limit;
    segment->offset = point_sub(segment->points[2], segment->points[0]);
}

static void order_segments(struct msdf_shape *shape, struct msdf_tile *tile)
{
    int count = 0, colour, kind, i;
    for (i = 0; i < shape->segment_count; i += 1) {
        prepare_segment(&shape->segments[i]);
    }
    for (colour = 0; colour < colour_classes; colour += 1) {
        for (kind = kinds - 1; kind >= 0; kind -= 1) {
            for (i = 0; i < shape->segment_count; i += 1) {
                if (colour_class(shape->segments[i].colour) == colour && shape->segments[i].linear == kind) {
                    tile->order[count++] = (short)i;
                }
            }
        }
        tile->class_ends[colour] = (short)count;
    }
}

static float field_value(double distance, double range)
{
    return (float)clamp_unit(distance / range + 0.5);
}

static void sample_field(const struct msdf_shape *shape, struct msdf_tile *tile)
{
    struct msdf_hit hits[hit_count];
    struct msdf_point centre;
    float *texel = tile->field;
    int column, row, channel;
    for (row = 0; row < tile->height; row += 1) {
        for (column = 0; column < tile->width; column += 1, texel += channel_count) {
            centre = point_make((double)column + 0.5, (double)row + 0.5);
            msdf_channel_hits(shape, tile, centre, hits);
            for (channel = 0; channel < channel_count; channel += 1) {
                texel[channel] = field_value(msdf_pseudo_distance(shape, &hits[channel], centre), tile->range);
            }
        }
    }
}

static int is_filled(const struct msdf_tile *tile, double column)
{
    int total = 0, i;
    for (i = 0; i < tile->crossing_count; i += 1) {
        if (tile->crossing_columns[i] <= column) {
            total += tile->crossing_steps[i];
        }
    }
    return total != 0;
}

static void invert_texel(float *texel)
{
    texel[0] = (float)1.0 - texel[0];
    texel[1] = (float)1.0 - texel[1];
    texel[2] = (float)1.0 - texel[2];
}

static int match_row(const struct msdf_shape *shape, struct msdf_tile *tile, int row)
{
    float *texel = tile->field + row * tile->width * channel_count, median;
    signed char *match = tile->sign_match + row * tile->width;
    int ambiguous = 0, column, filled;
    msdf_row_crossings(shape, tile, (double)row + 0.5);
    for (column = 0; column < tile->width; column += 1, texel += channel_count) {
        filled = is_filled(tile, (double)column + 0.5);
        median = median_texel(texel);
        match[column] = 0;
        if (median == (float)0.5) {
            ambiguous = 1;
        } else if ((median > (float)0.5) != filled) {
            invert_texel(texel);
            match[column] = -1;
        } else {
            match[column] = 1;
        }
    }
    return ambiguous;
}

static int neighbour_votes(const struct msdf_tile *tile, int column, int row)
{
    const signed char *match = tile->sign_match + row * tile->width + column;
    int votes = 0;
    votes += column > 0 ? match[-1] : 0;
    votes += column < tile->width - 1 ? match[1] : 0;
    votes += row > 0 ? match[-tile->width] : 0;
    votes += row < tile->height - 1 ? match[tile->width] : 0;
    return votes;
}

static void resolve_ambiguous(struct msdf_tile *tile)
{
    int column, row;
    for (row = 0; row < tile->height; row += 1) {
        for (column = 0; column < tile->width; column += 1) {
            if (tile->sign_match[row * tile->width + column] == 0 && neighbour_votes(tile, column, row) < 0) {
                invert_texel(tile->field + (row * tile->width + column) * channel_count);
            }
        }
    }
}

static void correct_sign(const struct msdf_shape *shape, struct msdf_tile *tile)
{
    int ambiguous = 0, row;
    for (row = 0; row < tile->height; row += 1) {
        ambiguous |= match_row(shape, tile, row);
    }
    if (ambiguous) {
        resolve_ambiguous(tile);
    }
}

static unsigned char quantised(float value)
{
    if (!(value > (float)0.0)) {
        return 0;
    }
    value = value > (float)1.0 ? (float)1.0 : value;
    return (unsigned char)(value * (float)255.0 + (float)0.5);
}

static void write_pixels(const struct msdf_tile *tile, unsigned char *pixels, int stride)
{
    const float *texel;
    unsigned char *target;
    int column, row, channel;
    for (row = 0; row < tile->height; row += 1) {
        texel = tile->field + (tile->height - 1 - row) * tile->width * channel_count;
        target = pixels + row * stride;
        for (column = 0; column < tile->width * channel_count; column += channel_count) {
            for (channel = 0; channel < channel_count; channel += 1) {
                target[column + channel] = quantised(texel[column + channel]);
            }
        }
    }
}

int msdf_generate(struct msdf_shape *shape, struct msdf_tile *tile, unsigned char *pixels, int stride)
{
    if (shape->overflow || tile->width * tile->height > MSDF_TEXEL_CAPACITY || tile->width < 1 || tile->height < 1) {
        return -1;
    }
    order_segments(shape, tile);
    sample_field(shape, tile);
    msdf_correct_errors(shape, tile);
    correct_sign(shape, tile);
    write_pixels(tile, pixels, stride);
    return 0;
}

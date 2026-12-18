#include "msdf_internal.h"

enum { stencil_error = 1, stencil_protected = 2 };
enum { artifact_candidate = 1, artifact_found = 2 };
enum { neighbour_count = 4, diagonal_count = 4 };

static const double protection_tolerance = 1.001;
static const double deviation_ratio = 10.0 / 9.0;
static const double improve_ratio = 10.0 / 9.0;
static const float artifact_margin = (float)0.01;

struct artifact_probe {
    const struct msdf_shape *shape;
    const struct msdf_tile *tile;
    const float *texel;
    struct msdf_point centre;
    struct msdf_point direction;
    double span;
    int is_protected;
    int checks_distance;
};

struct texel_pair {
    const float *near;
    const float *far;
    float near_median;
    float far_median;
};

struct diagonal_terms {
    float base[3];
    float sides[3];
    float linear[3];
    float square[3];
    float extremes[3];
    float corner_median;
    float opposite_median;
};

struct channel_pick {
    int first;
    int second;
};

static float mix_float(float from, float target, float weight)
{
    return from * ((float)1.0 - weight) + target * weight;
}

static double mix_double(double from, double target, double weight)
{
    return from * (1.0 - weight) + target * weight;
}

static float edge_distance(float value)
{
    return __builtin_fabsf(value - (float)0.5);
}

static double median_double(double first, double second, double third)
{
    double low = first < second ? first : second;
    double high = first > second ? first : second;
    double middle = high < third ? high : third;
    return low > middle ? low : middle;
}

static float mixed_median(const float *near, const float *far, float weight)
{
    return median_of(mix_float(near[0], far[0], weight), mix_float(near[1], far[1], weight),
                     mix_float(near[2], far[2], weight));
}

static int edge_in_channel(const float *near, const float *far, int channel)
{
    float weight = (near[channel] - (float)0.5) / (near[channel] - far[channel]);
    float mixed[3];
    if (!(weight > (float)0.0 && weight < (float)1.0)) {
        return 0;
    }
    mixed[0] = mix_float(near[0], far[0], weight);
    mixed[1] = mix_float(near[1], far[1], weight);
    mixed[2] = mix_float(near[2], far[2], weight);
    return median_of(mixed[0], mixed[1], mixed[2]) == mixed[channel];
}

static void protect_pair(struct msdf_tile *tile, int first_index, int second_index)
{
    const float *first = tile->field + first_index * channel_count;
    const float *second = tile->field + second_index * channel_count;
    float first_median = median_texel(first), second_median = median_texel(second);
    float radius = (float)(protection_tolerance * (1.0 / tile->range));
    int channel, first_hits = 0, second_hits = 0;
    if (!(edge_distance(first_median) + edge_distance(second_median) < radius)) {
        return;
    }
    for (channel = 0; channel < channel_count; channel += 1) {
        if (edge_in_channel(first, second, channel)) {
            first_hits |= first[channel] != first_median;
            second_hits |= second[channel] != second_median;
        }
    }
    tile->stencil[first_index] |= first_hits ? stencil_protected : 0;
    tile->stencil[second_index] |= second_hits ? stencil_protected : 0;
}

static void protect_edges(struct msdf_tile *tile)
{
    int width = tile->width, column, row, index;
    for (row = 0; row < tile->height; row += 1) {
        for (column = 0; column < width; column += 1) {
            index = row * width + column;
            if (column < width - 1) {
                protect_pair(tile, index, index + 1);
            }
            if (row < tile->height - 1) {
                protect_pair(tile, index, index + width);
            }
            if (column < width - 1 && row < tile->height - 1) {
                protect_pair(tile, index, index + width + 1);
                protect_pair(tile, index + 1, index + width);
            }
        }
    }
}

static void protect_texel(struct msdf_tile *tile, long long column, long long row)
{
    if (column >= 0 && row >= 0 && column < tile->width && row < tile->height) {
        tile->stencil[row * tile->width + column] |= stencil_protected;
    }
}

static void protect_corners(const struct msdf_shape *shape, struct msdf_tile *tile)
{
    const struct msdf_segment *segment;
    long long left, bottom;
    int common, i;
    for (i = 0; i < shape->segment_count; i += 1) {
        segment = &shape->segments[i];
        common = shape->segments[segment->previous].colour & segment->colour;
        if ((common & (common - 1)) != 0) {
            continue;
        }
        left = (long long)floor_of(segment->points[0].horizontal - 0.5);
        bottom = (long long)floor_of(segment->points[0].vertical - 0.5);
        protect_texel(tile, left, bottom);
        protect_texel(tile, left + 1, bottom);
        protect_texel(tile, left, bottom + 1);
        protect_texel(tile, left + 1, bottom + 1);
    }
}

static int range_test(const struct artifact_probe *probe, const double ends[2], double fraction, const double values[3])
{
    double start_value = values[0], end_value = values[1], middle = values[2];
    double start_span = (fraction - ends[0]) * probe->span, end_span = (ends[1] - fraction) * probe->span;
    if (!((start_value > 0.5 && end_value > 0.5 && middle <= 0.5) || (start_value < 0.5 && end_value < 0.5 && middle >= 0.5) ||
          (!probe->is_protected && median_double(start_value, end_value, middle) != middle))) {
        return 0;
    }
    if (!(__builtin_fabs(middle - start_value) <= start_span && __builtin_fabs(middle - end_value) <= end_span)) {
        return artifact_candidate | artifact_found;
    }
    return artifact_candidate;
}

static void bilinear_sample(const struct msdf_tile *tile, struct msdf_point point, float sample[3])
{
    double left = floor_of(point.horizontal - 0.5), bottom = floor_of(point.vertical - 0.5);
    double weight_x = point.horizontal - left - 0.5, weight_y = point.vertical - bottom - 0.5;
    int columns[2], rows[2], channel;
    const float *corners[4];
    columns[0] = left > 0.0 ? (int)left : 0;
    rows[0] = bottom > 0.0 ? (int)bottom : 0;
    columns[1] = left + 1.0 > 0.0 ? (int)(left + 1.0) : 0;
    rows[1] = bottom + 1.0 > 0.0 ? (int)(bottom + 1.0) : 0;
    columns[0] = columns[0] < tile->width - 1 ? columns[0] : tile->width - 1;
    columns[1] = columns[1] < tile->width - 1 ? columns[1] : tile->width - 1;
    rows[0] = rows[0] < tile->height - 1 ? rows[0] : tile->height - 1;
    rows[1] = rows[1] < tile->height - 1 ? rows[1] : tile->height - 1;
    corners[0] = tile->field + (rows[0] * tile->width + columns[0]) * channel_count;
    corners[1] = tile->field + (rows[0] * tile->width + columns[1]) * channel_count;
    corners[2] = tile->field + (rows[1] * tile->width + columns[0]) * channel_count;
    corners[3] = tile->field + (rows[1] * tile->width + columns[1]) * channel_count;
    for (channel = 0; channel < channel_count; channel += 1) {
        sample[channel] = (float)mix_double(mix_double(corners[0][channel], corners[1][channel], weight_x),
                                            mix_double(corners[2][channel], corners[3][channel], weight_x), weight_y);
    }
}

static int distance_improves(const struct artifact_probe *probe, double fraction)
{
    struct msdf_point step = point_scale(probe->direction, fraction);
    struct msdf_point position = point_add(probe->centre, step);
    struct msdf_hit hits[hit_count];
    float old_texel[3], new_texel[3], own_median = median_texel(probe->texel);
    double weight = (1.0 - __builtin_fabs(step.horizontal)) * (1.0 - __builtin_fabs(step.vertical)), reference;
    int channel;
    bilinear_sample(probe->tile, position, old_texel);
    for (channel = 0; channel < channel_count; channel += 1) {
        new_texel[channel] = old_texel[channel] + (float)(weight * (double)(own_median - probe->texel[channel]));
    }
    msdf_channel_hits(probe->shape, probe->tile, position, hits);
    reference = (1.0 / probe->tile->range) * msdf_pseudo_distance(probe->shape, &hits[hit_nearest], position) + 0.5;
    return improve_ratio * __builtin_fabs((double)median_texel(new_texel) - reference) <
           __builtin_fabs((double)median_texel(old_texel) - reference);
}

static int evaluate(const struct artifact_probe *probe, double fraction, int flags)
{
    if (!probe->checks_distance) {
        return (flags & artifact_found) != 0;
    }
    if (!(flags & artifact_candidate)) {
        return 0;
    }
    return (flags & artifact_found) != 0 || distance_improves(probe, fraction);
}

static int linear_crossing(const struct artifact_probe *probe, const struct texel_pair *pair, struct channel_pick pick)
{
    static const double ends[2] = { 0.0, 1.0 };
    float near_delta = pair->near[pick.second] - pair->near[pick.first];
    float far_delta = pair->far[pick.second] - pair->far[pick.first];
    float weight = near_delta / (near_delta - far_delta);
    double values[3];
    if (!(weight > artifact_margin && weight < (float)1.0 - artifact_margin)) {
        return 0;
    }
    values[0] = pair->near_median;
    values[1] = pair->far_median;
    values[2] = mixed_median(pair->near, pair->far, weight);
    return evaluate(probe, weight, range_test(probe, ends, weight, values));
}

static int has_linear_artifact(const struct artifact_probe *probe, const float *far)
{
    static const struct channel_pick picks[3] = { { 0, 1 }, { 1, 2 }, { 2, 0 } };
    struct texel_pair pair;
    int i;
    pair.near = probe->texel;
    pair.far = far;
    pair.near_median = median_texel(probe->texel);
    pair.far_median = median_texel(far);
    if (!(edge_distance(pair.near_median) > edge_distance(pair.far_median))) {
        return 0;
    }
    for (i = 0; i < 3; i += 1) {
        if (linear_crossing(probe, &pair, picks[i])) {
            return 1;
        }
    }
    return 0;
}

static float curve_median(const struct diagonal_terms *terms, float weight)
{
    float values[3];
    int channel;
    for (channel = 0; channel < channel_count; channel += 1) {
        values[channel] = weight * (weight * terms->square[channel] + terms->linear[channel]) + terms->base[channel];
    }
    return median_of(values[0], values[1], values[2]);
}

static int extreme_flags(const struct artifact_probe *probe, const struct diagonal_terms *terms, float weight,
                         struct channel_pick pick)
{
    float extremes[2], middle = curve_median(terms, weight), extreme_median;
    double ends[2], values[3];
    int flags = 0, i, upper;
    extremes[0] = terms->extremes[pick.first];
    extremes[1] = terms->extremes[pick.second];
    for (i = 0; i < 2; i += 1) {
        if (!(extremes[i] > (float)0.0 && extremes[i] < (float)1.0)) {
            continue;
        }
        upper = extremes[i] > weight;
        extreme_median = curve_median(terms, extremes[i]);
        ends[0] = upper ? 0.0 : (double)extremes[i];
        ends[1] = upper ? (double)extremes[i] : 1.0;
        values[0] = upper ? (double)terms->corner_median : (double)extreme_median;
        values[1] = upper ? (double)extreme_median : (double)terms->opposite_median;
        values[2] = middle;
        flags |= range_test(probe, ends, weight, values);
    }
    return flags;
}

static int diagonal_root(const struct artifact_probe *probe, const struct diagonal_terms *terms, double root,
                         struct channel_pick pick)
{
    static const double ends[2] = { 0.0, 1.0 };
    float weight = (float)root;
    double values[3];
    int flags;
    if (!(weight > artifact_margin && weight < (float)1.0 - artifact_margin)) {
        return 0;
    }
    values[0] = terms->corner_median;
    values[1] = terms->opposite_median;
    values[2] = curve_median(terms, weight);
    flags = range_test(probe, ends, weight, values) | extreme_flags(probe, terms, weight, pick);
    return evaluate(probe, weight, flags);
}

static int diagonal_crossing(const struct artifact_probe *probe, const struct diagonal_terms *terms, const float *opposite,
                             struct channel_pick pick)
{
    float corner_delta = terms->base[pick.second] - terms->base[pick.first];
    float sides_delta = terms->sides[pick.first] - terms->sides[pick.second];
    float opposite_delta = opposite[pick.second] - opposite[pick.first];
    double roots[2];
    msdf_solve_quadratic((double)(opposite_delta - sides_delta), (double)(sides_delta - corner_delta),
                         (double)corner_delta, roots);
    return diagonal_root(probe, terms, roots[0], pick) || diagonal_root(probe, terms, roots[1], pick);
}

static void diagonal_setup(struct diagonal_terms *terms, const float *const square[4])
{
    int channel;
    for (channel = 0; channel < channel_count; channel += 1) {
        terms->base[channel] = square[0][channel];
        terms->sides[channel] = square[0][channel] - square[1][channel] - square[2][channel];
        terms->linear[channel] = -square[0][channel] - terms->sides[channel];
        terms->square[channel] = square[3][channel] + terms->sides[channel];
        terms->extremes[channel] = -(float)0.5 * terms->linear[channel] / terms->square[channel];
    }
    terms->corner_median = median_texel(square[0]);
    terms->opposite_median = median_texel(square[3]);
}

static int has_diagonal_artifact(const struct artifact_probe *probe, const float *const square[4])
{
    static const struct channel_pick picks[3] = { { 0, 1 }, { 1, 2 }, { 2, 0 } };
    struct diagonal_terms terms;
    int i;
    if (!(edge_distance(median_texel(square[0])) >= edge_distance(median_texel(square[3])))) {
        return 0;
    }
    diagonal_setup(&terms, square);
    for (i = 0; i < 3; i += 1) {
        if (diagonal_crossing(probe, &terms, square[3], picks[i])) {
            return 1;
        }
    }
    return 0;
}

static const float *texel_at(const struct msdf_tile *tile, int column, int row)
{
    return tile->field + (row * tile->width + column) * channel_count;
}

static int inside(const struct msdf_tile *tile, int column, int row)
{
    return column >= 0 && row >= 0 && column < tile->width && row < tile->height;
}

static int side_artifact(struct artifact_probe *probe, int column, int row)
{
    static const int steps[neighbour_count][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 } };
    int i;
    for (i = 0; i < neighbour_count; i += 1) {
        if (!inside(probe->tile, column + steps[i][0], row + steps[i][1])) {
            continue;
        }
        probe->direction = point_make(steps[i][0], steps[i][1]);
        if (has_linear_artifact(probe, texel_at(probe->tile, column + steps[i][0], row + steps[i][1]))) {
            return 1;
        }
    }
    return 0;
}

static int corner_artifact(struct artifact_probe *probe, int column, int row)
{
    static const int steps[diagonal_count][2] = { { -1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 } };
    const float *square[4];
    int i, across, along;
    square[0] = probe->texel;
    for (i = 0; i < diagonal_count; i += 1) {
        across = column + steps[i][0];
        along = row + steps[i][1];
        if (!inside(probe->tile, across, along)) {
            continue;
        }
        square[1] = texel_at(probe->tile, across, row);
        square[2] = texel_at(probe->tile, column, along);
        square[3] = texel_at(probe->tile, across, along);
        probe->direction = point_make(steps[i][0], steps[i][1]);
        if (has_diagonal_artifact(probe, square)) {
            return 1;
        }
    }
    return 0;
}

static int texel_has_artifact(struct artifact_probe *probe, int column, int row)
{
    double side_span = deviation_ratio * (1.0 / probe->tile->range);
    probe->texel = texel_at(probe->tile, column, row);
    probe->centre = point_make((double)column + 0.5, (double)row + 0.5);
    probe->is_protected = (probe->tile->stencil[row * probe->tile->width + column] & stencil_protected) != 0;
    probe->span = side_span;
    if (side_artifact(probe, column, row)) {
        return 1;
    }
    probe->span = side_span * __builtin_sqrt(2.0);
    return corner_artifact(probe, column, row);
}

static void find_errors(const struct msdf_shape *shape, struct msdf_tile *tile, int checks_distance)
{
    struct artifact_probe probe;
    int column, row, index;
    probe.shape = shape;
    probe.tile = tile;
    probe.checks_distance = checks_distance;
    for (row = 0; row < tile->height; row += 1) {
        for (column = 0; column < tile->width; column += 1) {
            index = row * tile->width + column;
            if (checks_distance && (tile->stencil[index] & stencil_error)) {
                continue;
            }
            if (texel_has_artifact(&probe, column, row)) {
                tile->stencil[index] |= stencil_error;
            }
        }
    }
}

static void mark_all(struct msdf_tile *tile, unsigned char bits)
{
    int index;
    for (index = 0; index < tile->width * tile->height; index += 1) {
        tile->stencil[index] = (unsigned char)(bits ? tile->stencil[index] | bits : 0);
    }
}

static void apply_errors(struct msdf_tile *tile)
{
    float *texel, median;
    int index;
    for (index = 0; index < tile->width * tile->height; index += 1) {
        if (tile->stencil[index] & stencil_error) {
            texel = tile->field + index * channel_count;
            median = median_texel(texel);
            texel[0] = median;
            texel[1] = median;
            texel[2] = median;
        }
    }
}

void msdf_correct_errors(const struct msdf_shape *shape, struct msdf_tile *tile)
{
    mark_all(tile, 0);
    protect_corners(shape, tile);
    protect_edges(tile);
    find_errors(shape, tile, 0);
    mark_all(tile, stencil_protected);
    find_errors(shape, tile, 1);
    apply_errors(tile);
}

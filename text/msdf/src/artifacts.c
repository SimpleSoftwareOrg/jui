#include "internal.h"

enum { flag_candidate = 1, flag_found = 2, neighbour_count = 4, pick_count = 3, square_corner = 0, square_across = 1, square_along = 2, square_opposite = 3 };
enum { value_start = 0, value_end = 1, value_middle = 2, value_count = 3, end_low = 0, end_high = 1, end_count = 2, falling_orders = 7 };

static const double deviation_ratio = 1.1111111111111112;
static const double improve_ratio = 1.1111111111111112;
static const float artifact_margin = 0.01f;
static const double square_root_of_two = 1.4142135623730951;

struct artifact_probe {
    const struct msdf_shape *shape;
    const struct msdf_tile *tile;
    const float *texel;
    struct msdf_point centre;
    struct msdf_point direction;
    double span;
    bool is_guarded;
    bool checks_distance;
};

struct texel_pair {
    const float *near;
    const float *far;
    float near_median;
    float far_median;
};

struct diagonal_terms {
    float base[msdf_channels];
    float sides[msdf_channels];
    float linear[msdf_channels];
    float square[msdf_channels];
    float extremes[msdf_channels];
    float corner_median;
    float opposite_median;
};

struct channel_pick {
    int32_t first;
    int32_t second;
};

static const struct channel_pick picks[pick_count] = {{channel_red, channel_green}, {channel_green, channel_blue}, {channel_blue, channel_red}};
static const double whole_ends[end_count] = {0.0, 1.0};

static int32_t clamped_index(double value, int32_t limit) {
    int32_t index = value > 0.0 ? msdf_whole(value) : 0;
    return index < limit - 1 ? index : limit - 1;
}

static double mix_double(double from, double target, double weight) {
    return from * (1.0 - weight) + target * weight;
}

static void bilinear_sample(const struct msdf_tile *tile, struct msdf_point point, float sample[msdf_channels]) {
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

static float edge_distance(float value) {
    return __builtin_fabsf(value - field_half);
}

static float mix_float(float from, float target, float weight) {
    return from * (1.0f - weight) + target * weight;
}

static double median_double(double first, double second, double third) {
    double low = first < second ? first : second;
    double high = first > second ? first : second;
    double middle = high < third ? high : third;
    return low > middle ? low : middle;
}

static float mixed_median(const float *near, const float *far, float weight) {
    return median_of(mix_float(near[channel_red], far[channel_red], weight), mix_float(near[channel_green], far[channel_green], weight),
                     mix_float(near[channel_blue], far[channel_blue], weight));
}

static bool crosses_edge(const struct artifact_probe *probe, const double values[value_count]) {
    double start = values[value_start];
    double end = values[value_end];
    double middle = values[value_middle];
    bool dips = start > unit_half && end > unit_half && middle <= unit_half;
    bool rises = start < unit_half && end < unit_half && middle >= unit_half;
    return dips || rises || (!probe->is_guarded && median_double(start, end, middle) != middle);
}

static int32_t range_test(const struct artifact_probe *probe, const double ends[end_count], double fraction, const double values[value_count]) {
    if (!crosses_edge(probe, values)) {
        return 0;
    }
    double start_span = (fraction - ends[end_low]) * probe->span;
    double end_span = (ends[end_high] - fraction) * probe->span;
    double middle = values[value_middle];
    if (!(__builtin_fabs(middle - values[value_start]) <= start_span && __builtin_fabs(middle - values[value_end]) <= end_span)) {
        return flag_candidate | flag_found;
    }
    return flag_candidate;
}

static bool distance_improves(const struct artifact_probe *probe, double fraction) {
    struct msdf_point step = point_scale(probe->direction, fraction);
    struct msdf_point position = point_add(probe->centre, step);
    float old_texel[msdf_channels];
    float new_texel[msdf_channels];
    float own_median = median_texel(probe->texel);
    double weight = (1.0 - __builtin_fabs(step.horizontal)) * (1.0 - __builtin_fabs(step.vertical));
    bilinear_sample(probe->tile, position, old_texel);
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        new_texel[channel] = old_texel[channel] + (float)(weight * (double)(own_median - probe->texel[channel]));
    }
    double reference = (1.0 / probe->tile->range) * msdf_nearest_distance(probe->shape, probe->tile, position) + unit_half;
    return improve_ratio * __builtin_fabs((double)median_texel(new_texel) - reference) < __builtin_fabs((double)median_texel(old_texel) - reference);
}

static bool evaluate(const struct artifact_probe *probe, double fraction, int32_t flags) {
    if (!probe->checks_distance) {
        return (flags & flag_found) != 0;
    }
    if ((flags & flag_candidate) == 0) {
        return false;
    }
    return (flags & flag_found) != 0 || distance_improves(probe, fraction);
}

static bool inside_margin(float weight) {
    return weight > artifact_margin && weight < 1.0f - artifact_margin;
}

static bool linear_crossing(const struct artifact_probe *probe, const struct texel_pair *pair, struct channel_pick pick) {
    float near_delta = pair->near[pick.second] - pair->near[pick.first];
    float far_delta = pair->far[pick.second] - pair->far[pick.first];
    float weight = near_delta / (near_delta - far_delta);
    if (!inside_margin(weight)) {
        return false;
    }
    double values[value_count] = {pair->near_median, pair->far_median, mixed_median(pair->near, pair->far, weight)};
    return evaluate(probe, weight, range_test(probe, whole_ends, weight, values));
}

static bool has_linear_artifact(const struct artifact_probe *probe, const float *far) {
    struct texel_pair pair = {probe->texel, far, median_texel(probe->texel), median_texel(far)};
    if (!(edge_distance(pair.near_median) > edge_distance(pair.far_median))) {
        return false;
    }
    for (int32_t index = 0; index < pick_count; index++) {
        if (linear_crossing(probe, &pair, picks[index])) {
            return true;
        }
    }
    return false;
}

static float curve_median(const struct diagonal_terms *terms, float weight) {
    float values[msdf_channels];
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        values[channel] = weight * (weight * terms->square[channel] + terms->linear[channel]) + terms->base[channel];
    }
    return median_of(values[channel_red], values[channel_green], values[channel_blue]);
}

static int32_t extreme_flag(const struct artifact_probe *probe, const struct diagonal_terms *terms, float weight, float extreme) {
    if (!(extreme > 0.0f && extreme < 1.0f)) {
        return 0;
    }
    bool upper = extreme > weight;
    float extreme_median = curve_median(terms, extreme);
    double ends[end_count] = {upper ? 0.0 : (double)extreme, upper ? (double)extreme : 1.0};
    double start = upper ? (double)terms->corner_median : (double)extreme_median;
    double end = upper ? (double)extreme_median : (double)terms->opposite_median;
    double values[value_count] = {start, end, curve_median(terms, weight)};
    return range_test(probe, ends, weight, values);
}

static int32_t extreme_flags(const struct artifact_probe *probe, const struct diagonal_terms *terms, float weight, struct channel_pick pick) {
    return extreme_flag(probe, terms, weight, terms->extremes[pick.first]) | extreme_flag(probe, terms, weight, terms->extremes[pick.second]);
}

static bool diagonal_root(const struct artifact_probe *probe, const struct diagonal_terms *terms, double root, struct channel_pick pick) {
    float weight = (float)root;
    if (!inside_margin(weight)) {
        return false;
    }
    double values[value_count] = {terms->corner_median, terms->opposite_median, curve_median(terms, weight)};
    int32_t flags = range_test(probe, whole_ends, weight, values) | extreme_flags(probe, terms, weight, pick);
    return evaluate(probe, weight, flags);
}

static bool diagonal_crossing(const struct artifact_probe *probe, const struct diagonal_terms *terms, const float *opposite, struct channel_pick pick) {
    float corner_delta = terms->base[pick.second] - terms->base[pick.first];
    float sides_delta = terms->sides[pick.first] - terms->sides[pick.second];
    float opposite_delta = opposite[pick.second] - opposite[pick.first];
    double roots[quadratic_roots];
    msdf_solve_quadratic((double)(opposite_delta - sides_delta), (double)(sides_delta - corner_delta), (double)corner_delta, roots);
    return diagonal_root(probe, terms, roots[end_low], pick) || diagonal_root(probe, terms, roots[end_high], pick);
}

static void diagonal_setup(struct diagonal_terms *terms, const float *const square[corner_count]) {
    for (int32_t channel = 0; channel < msdf_channels; channel++) {
        terms->base[channel] = square[square_corner][channel];
        terms->sides[channel] = square[square_corner][channel] - square[square_across][channel] - square[square_along][channel];
        terms->linear[channel] = -square[square_corner][channel] - terms->sides[channel];
        terms->square[channel] = square[square_opposite][channel] + terms->sides[channel];
        terms->extremes[channel] = -field_half * terms->linear[channel] / terms->square[channel];
    }
    terms->corner_median = median_texel(square[square_corner]);
    terms->opposite_median = median_texel(square[square_opposite]);
}

static bool has_diagonal_artifact(const struct artifact_probe *probe, const float *const square[corner_count]) {
    if (!(edge_distance(median_texel(square[square_corner])) >= edge_distance(median_texel(square[square_opposite])))) {
        return false;
    }
    struct diagonal_terms terms;
    diagonal_setup(&terms, square);
    for (int32_t index = 0; index < pick_count; index++) {
        if (diagonal_crossing(probe, &terms, square[square_opposite], picks[index])) {
            return true;
        }
    }
    return false;
}

static const float *texel_at(const struct msdf_tile *tile, int32_t column, int32_t row) {
    return tile->field + (row * tile->width + column) * msdf_channels;
}

static bool inside(const struct msdf_tile *tile, int32_t column, int32_t row) {
    return column >= 0 && row >= 0 && column < tile->width && row < tile->height;
}

static bool can_cross(uint32_t orders) {
    return (orders & orders >> msdf_channels & falling_orders) != 0;
}

static uint32_t order_of(const float *texel) {
    uint32_t order = 0;
    for (int32_t index = 0; index < pick_count; index++) {
        float first = texel[picks[index].first];
        float second = texel[picks[index].second];
        order |= (uint32_t)(first > second) << index | (uint32_t)(first < second) << (index + msdf_channels);
    }
    return order;
}

static uint32_t order_at(const struct msdf_tile *tile, int32_t column, int32_t row) {
    return order_of(texel_at(tile, column, row));
}

static uint32_t column_orders(const struct msdf_tile *tile, int32_t column, int32_t row) {
    if (column >= tile->width) {
        return 0;
    }
    uint32_t orders = order_at(tile, column, row);
    orders |= row > 0 ? order_at(tile, column, row - 1) : 0;
    return row + 1 < tile->height ? orders | order_at(tile, column, row + 1) : orders;
}

void msdf_decide_plain(struct msdf_tile *tile) {
    for (int32_t row = 0; row < tile->height; row++) {
        uint32_t before = 0;
        uint32_t here = column_orders(tile, 0, row);
        for (int32_t column = 0; column < tile->width; column++) {
            uint32_t after = column_orders(tile, column + 1, row);
            bit_put(tile->decided, row * tile->width + column, !can_cross(before | here | after));
            before = here;
            here = after;
        }
    }
}

static bool side_artifact(struct artifact_probe *probe, int32_t column, int32_t row) {
    static const int32_t steps[neighbour_count][end_count] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
    for (int32_t index = 0; index < neighbour_count; index++) {
        int32_t across = column + steps[index][end_low];
        int32_t along = row + steps[index][end_high];
        if (!inside(probe->tile, across, along)) {
            continue;
        }
        probe->direction = point_make(steps[index][end_low], steps[index][end_high]);
        if (has_linear_artifact(probe, texel_at(probe->tile, across, along))) {
            return true;
        }
    }
    return false;
}

static bool corner_artifact(struct artifact_probe *probe, int32_t column, int32_t row) {
    static const int32_t steps[corner_count][end_count] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    for (int32_t index = 0; index < corner_count; index++) {
        int32_t across = column + steps[index][end_low];
        int32_t along = row + steps[index][end_high];
        if (!inside(probe->tile, across, along)) {
            continue;
        }
        const float *square[corner_count] = {probe->texel, texel_at(probe->tile, across, row), texel_at(probe->tile, column, along),
                                             texel_at(probe->tile, across, along)};
        probe->direction = point_make(steps[index][end_low], steps[index][end_high]);
        if (has_diagonal_artifact(probe, square)) {
            return true;
        }
    }
    return false;
}

static bool texel_has_artifact(struct artifact_probe *probe, int32_t column, int32_t row) {
    double side_span = deviation_ratio * (1.0 / probe->tile->range);
    probe->texel = texel_at(probe->tile, column, row);
    probe->centre = point_make((double)column + unit_half, (double)row + unit_half);
    probe->is_guarded = bit_get(probe->tile->guarded, row * probe->tile->width + column);
    probe->span = side_span;
    if (side_artifact(probe, column, row)) {
        return true;
    }
    probe->span = side_span * square_root_of_two;
    return corner_artifact(probe, column, row);
}

void msdf_find_errors(const struct msdf_shape *shape, struct msdf_tile *tile, bool checks_distance) {
    struct artifact_probe probe = {.shape = shape, .tile = tile, .checks_distance = checks_distance};
    for (int32_t row = 0; row < tile->height; row++) {
        for (int32_t column = 0; column < tile->width; column++) {
            int32_t index = row * tile->width + column;
            if (bit_get(tile->decided, index) || (checks_distance && bit_get(tile->flagged, index))) {
                continue;
            }
            if (texel_has_artifact(&probe, column, row)) {
                bit_put(tile->flagged, index, true);
            }
        }
    }
}

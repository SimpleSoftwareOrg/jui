#include "sdf.h"

enum { grid_cells = sdf_side_limit * sdf_side_limit };

static const float far_away = 1e20f;
static float outer_grid[grid_cells];
static float inner_grid[grid_cells];
static float line_values[sdf_side_limit];
static int line_parabolas[sdf_side_limit];
static float line_bounds[sdf_side_limit + 1];

int sdf_scratch_bytes(void)
{
    return (int)(sizeof outer_grid + sizeof inner_grid + sizeof line_values + sizeof line_parabolas +
                 sizeof line_bounds);
}

static void seed_pixel(int index, float alpha)
{
    float offset = 0.5f - alpha;
    if (alpha <= 0.0f) {
        outer_grid[index] = far_away;
        inner_grid[index] = 0.0f;
        return;
    }
    if (alpha >= 1.0f) {
        outer_grid[index] = 0.0f;
        inner_grid[index] = far_away;
        return;
    }
    outer_grid[index] = offset > 0.0f ? offset * offset : 0.0f;
    inner_grid[index] = offset < 0.0f ? offset * offset : 0.0f;
}

static float parabola_crossing(int current, int previous)
{
    float lifted = line_values[current] + (float)(current * current);
    float lifted_previous = line_values[previous] + (float)(previous * previous);
    return (lifted - lifted_previous) / (float)(2 * (current - previous));
}

static void build_envelope(int length)
{
    int index, hull = 0;
    float crossing;
    line_parabolas[0] = 0;
    line_bounds[0] = -far_away;
    line_bounds[1] = far_away;
    for (index = 1; index < length; index += 1) {
        crossing = parabola_crossing(index, line_parabolas[hull]);
        while (hull > 0 && crossing <= line_bounds[hull]) {
            hull -= 1;
            crossing = parabola_crossing(index, line_parabolas[hull]);
        }
        hull += 1;
        line_parabolas[hull] = index;
        line_bounds[hull] = crossing;
        line_bounds[hull + 1] = far_away;
    }
}

static void transform_line(float *grid, int offset, int step, int length)
{
    int index, hull = 0, nearest;
    for (index = 0; index < length; index += 1) {
        line_values[index] = grid[offset + index * step];
    }
    build_envelope(length);
    for (index = 0; index < length; index += 1) {
        while (line_bounds[hull + 1] < (float)index) {
            hull += 1;
        }
        nearest = line_parabolas[hull];
        grid[offset + index * step] = line_values[nearest] + (float)((index - nearest) * (index - nearest));
    }
}

static void transform_grid(float *grid, int width, int height)
{
    int index;
    for (index = 0; index < width; index += 1) {
        transform_line(grid, index, width, height);
    }
    for (index = 0; index < height; index += 1) {
        transform_line(grid, index * width, 1, width);
    }
}

static float signed_distance(int index)
{
    return __builtin_sqrtf(outer_grid[index]) - __builtin_sqrtf(inner_grid[index]);
}

static unsigned char block_value(const struct sdf_tile *tile, int column, int row)
{
    float total = 0.0f, value;
    int i, j;
    for (j = 0; j < tile->factor; j += 1) {
        for (i = 0; i < tile->factor; i += 1) {
            total += signed_distance((row * tile->factor + j) * tile->width + column * tile->factor + i);
        }
    }
    total /= (float)(tile->factor * tile->factor * tile->factor);
    value = 0.5f - total / tile->range;
    value = value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
    return (unsigned char)(value * 255.0f + 0.5f);
}

static int tile_fits(const struct sdf_tile *tile)
{
    return tile->factor > 0 && tile->width > 0 && tile->height > 0 && tile->width <= sdf_side_limit &&
           tile->height <= sdf_side_limit && tile->width % tile->factor == 0 && tile->height % tile->factor == 0 &&
           tile->range > 0.0f;
}

int sdf_build(const struct sdf_tile *tile, unsigned char *field, int field_stride)
{
    int i, j;
    if (!tile_fits(tile)) {
        return 0;
    }
    for (j = 0; j < tile->height; j += 1) {
        for (i = 0; i < tile->width; i += 1) {
            seed_pixel(j * tile->width + i, (float)tile->coverage[j * tile->stride + i] / 255.0f);
        }
    }
    transform_grid(outer_grid, tile->width, tile->height);
    transform_grid(inner_grid, tile->width, tile->height);
    for (j = 0; j < tile->height / tile->factor; j += 1) {
        for (i = 0; i < tile->width / tile->factor; i += 1) {
            field[j * field_stride + i] = block_value(tile, i, j);
        }
    }
    return 1;
}

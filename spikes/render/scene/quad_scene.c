#include "quad_scene.h"

enum {
    glyph_ring = 0,
    glyph_plus = 1,
    glyph_bar = 2,
    glyph_block = 3,
    glyph_count = 4,
    glyph_ring_outer = 49,
    glyph_ring_inner = 16,
    glyph_stroke_low = 6,
    glyph_stroke_high = 10,
    glyph_margin = 2,
    full_coverage = 255
};

static const uint64_t digest_offset_basis = 0xcbf29ce484222325u;
static const uint64_t digest_prime = 0x100000001b3u;

typedef struct {
    float left;
    float top;
    float width;
    float height;
    uint32_t fill;
    uint32_t edge;
    float radius;
    float border;
} BoxSpec;

static const BoxSpec scene_boxes[] = {
    {40, 40, 400, 240, 0xfff8f8f8u, 0xffc0c0c0u, 12, 2},
    {80, 200, 160, 48, 0xffd07a1eu, 0xffd07a1eu, 8, 0},
    {280, 200, 120, 48, 0xff60c040u, 0xff206010u, 24, 3},
    {300, 60, 180, 100, 0x800000ffu, 0x800000ffu, 0, 0},
};

static const uint8_t scene_glyph_sequence[] = {glyph_ring, glyph_plus, glyph_bar, glyph_block, glyph_ring, glyph_plus};

static const ScenePixelCheck scene_checks[] = {
    {5, 5, {scene_clear_red, scene_clear_green, scene_clear_blue, 255}, 0},
    {41, 41, {scene_clear_red, scene_clear_green, scene_clear_blue, 255}, 0},
    {200, 120, {248, 248, 248, 255}, 0},
    {240, 40, {192, 192, 192, 255}, 0},
    {160, 224, {30, 122, 208, 255}, 0},
    {340, 224, {64, 192, 96, 255}, 0},
    {340, 201, {16, 96, 32, 255}, 0},
    {460, 110, {136, 8, 12, 255}, 1},
    {400, 110, {252, 124, 124, 255}, 1},
    {88, 83, {0, 0, 0, 255}, 0},
    {88, 88, {248, 248, 248, 255}, 0},
    {88, 80, {248, 248, 248, 255}, 0},
    {108, 88, {0, 0, 0, 255}, 0},
    {102, 82, {248, 248, 248, 255}, 0},
    {148, 88, {0, 0, 0, 255}, 0},
};

static float glyph_u(uint32_t glyph, uint32_t offset) {
    return (float)((glyph % (scene_atlas_size / scene_glyph_cell)) * scene_glyph_cell + offset) / scene_atlas_size;
}

static float glyph_v(uint32_t glyph, uint32_t offset) {
    return (float)((glyph / (scene_atlas_size / scene_glyph_cell)) * scene_glyph_cell + offset) / scene_atlas_size;
}

static QuadInstance box_instance(BoxSpec spec) {
    QuadInstance instance = {
        .rect = {spec.left, spec.top, spec.width, spec.height},
        .fill = spec.fill,
        .edge = spec.edge,
        .shape = {spec.radius, spec.border, 0, 0},
        .atlas_rect = {0, 0, 0, 0},
    };
    return instance;
}

static QuadInstance glyph_instance(uint32_t slot, uint32_t glyph) {
    QuadInstance instance = {
        .rect = {(float)(80 + slot * 20), 80, scene_glyph_cell, scene_glyph_cell},
        .fill = 0xff000000u,
        .edge = 0xff000000u,
        .shape = {0, 0, 1, 0},
        .atlas_rect = {glyph_u(glyph, 0), glyph_v(glyph, 0), glyph_u(glyph, scene_glyph_cell),
                       glyph_v(glyph, scene_glyph_cell)},
    };
    return instance;
}

uint32_t scene_build_instances(QuadInstance *instances, uint32_t capacity) {
    uint32_t box_count = sizeof scene_boxes / sizeof scene_boxes[0];
    uint32_t glyph_total = sizeof scene_glyph_sequence;
    if (capacity < box_count + glyph_total) return 0;
    for (uint32_t index = 0; index < box_count; index++) {
        instances[index] = box_instance(scene_boxes[index]);
    }
    for (uint32_t slot = 0; slot < glyph_total; slot++) {
        instances[box_count + slot] = glyph_instance(slot, scene_glyph_sequence[slot]);
    }
    return box_count + glyph_total;
}

static int32_t centred(uint32_t offset) {
    return (int32_t)(offset * 2 + 1) - scene_glyph_cell;
}

static uint8_t glyph_texel(uint32_t glyph, uint32_t column, uint32_t row) {
    int32_t offset_x = centred(column);
    int32_t offset_y = centred(row);
    int32_t radius_squared = (offset_x * offset_x + offset_y * offset_y) / 4;
    int32_t band_x = column >= glyph_stroke_low && column < glyph_stroke_high;
    int32_t band_y = row >= glyph_stroke_low && row < glyph_stroke_high;
    int32_t inside = column >= glyph_margin && column < scene_glyph_cell - glyph_margin && row >= glyph_margin &&
                     row < scene_glyph_cell - glyph_margin;
    int32_t covered = 0;
    if (glyph == glyph_ring) covered = radius_squared <= glyph_ring_outer && radius_squared >= glyph_ring_inner;
    if (glyph == glyph_plus) covered = inside && (band_x || band_y);
    if (glyph == glyph_bar) covered = inside && band_x;
    if (glyph == glyph_block) covered = inside;
    return covered ? full_coverage : 0;
}

void scene_build_atlas(uint8_t *atlas) {
    uint32_t cells_per_row = scene_atlas_size / scene_glyph_cell;
    for (uint32_t row = 0; row < scene_atlas_size; row++) {
        for (uint32_t column = 0; column < scene_atlas_size; column++) {
            uint32_t glyph = (row / scene_glyph_cell) * cells_per_row + column / scene_glyph_cell;
            uint8_t value = glyph < glyph_count ? glyph_texel(glyph, column % scene_glyph_cell, row % scene_glyph_cell) : 0;
            atlas[row * scene_atlas_size + column] = value;
        }
    }
}

QuadViewport scene_viewport(void) {
    QuadViewport viewport = {{scene_width, scene_height}, {1.0f / scene_width, 1.0f / scene_height}};
    return viewport;
}

uint32_t scene_pixel_check_count(void) {
    return sizeof scene_checks / sizeof scene_checks[0];
}

ScenePixelCheck scene_pixel_check(uint32_t index) {
    return scene_checks[index];
}

static uint32_t channel_distance(uint8_t first, uint8_t second) {
    return first > second ? (uint32_t)(first - second) : (uint32_t)(second - first);
}

uint32_t scene_check_crop(const uint8_t *rgba, uint32_t row_stride) {
    uint32_t failures = 0;
    for (uint32_t index = 0; index < scene_pixel_check_count(); index++) {
        ScenePixelCheck check = scene_checks[index];
        const uint8_t *pixel = rgba + check.row * row_stride + check.column * 4u;
        uint32_t worst = 0;
        for (uint32_t channel = 0; channel < 4; channel++) {
            uint32_t distance = channel_distance(pixel[channel], check.rgba[channel]);
            worst = distance > worst ? distance : worst;
        }
        failures += worst > check.tolerance;
    }
    return failures;
}

uint64_t scene_crop_digest(const uint8_t *rgba, uint32_t row_stride) {
    uint64_t digest = digest_offset_basis;
    for (uint32_t row = 0; row < scene_crop_height; row++) {
        for (uint32_t byte = 0; byte < scene_crop_width * 4u; byte++) {
            digest = (digest ^ rgba[row * row_stride + byte]) * digest_prime;
        }
    }
    return digest;
}

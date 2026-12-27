#include "render/src/internal.h"

enum arc_constants { octant_bits = 13, octant_units = 8192, octant_mask = 8191, turn_mask = 65535, half_octants = 4, halves = 2, swap_bit = 2 };

static const float octant_radians = 0.78539816339744831f;
static const float sine_terms[] = {6.0f, 20.0f, 42.0f};
static const float cosine_terms[] = {2.0f, 12.0f, 30.0f, 56.0f};

static float sine_of(float angle) {
    float square = angle * angle;
    float series = 1.0f;
    for (uint32_t index = sizeof sine_terms / sizeof sine_terms[0]; index > 0; index--) {
        series = 1.0f - square / sine_terms[index - 1] * series;
    }
    return angle * series;
}

static float cosine_of(float angle) {
    float square = angle * angle;
    float series = 1.0f;
    for (uint32_t index = sizeof cosine_terms / sizeof cosine_terms[0]; index > 0; index--) {
        series = 1.0f - square / cosine_terms[index - 1] * series;
    }
    return series;
}

static bool swaps(uint32_t octant) {
    return ((octant + 1u) & swap_bit) != 0;
}

static struct list_vector turn_direction(int32_t turn) {
    uint32_t position = (uint32_t)turn & turn_mask;
    uint32_t octant = position >> octant_bits;
    uint32_t rest = position & octant_mask;
    uint32_t units = (octant & 1u) != 0 ? octant_units - rest : rest;
    float angle = (float)units * (octant_radians / (float)octant_units);
    float cosine = cosine_of(angle);
    float sine = sine_of(angle);
    struct list_vector direction = {swaps(octant) ? sine : cosine, swaps(octant) ? cosine : sine};
    bool right = octant < halves || octant >= half_octants + halves;
    direction.across = right ? direction.across : -direction.across;
    direction.down = octant < half_octants ? direction.down : -direction.down;
    return direction;
}

static float part_of(int32_t sweep) {
    if (sweep >= render_turn) {
        return (float)render_code_part_whole;
    }
    return sweep > (render_turn >> 1) ? (float)render_code_part_reflex : (float)render_code_part_wedge;
}

static void fill_arc(struct render_instance *instance, const float *extra, const float *radii, struct render_colour colour) {
    const float params[render_vector_size] = {(float)render_kind_arc, 0.0f, 0.0f, 0.0f};
    list_set_vector(instance->extra, extra);
    list_set_vector(instance->radii, radii);
    list_set_vector(instance->params, params);
    list_set_colour(instance->fill, colour);
    list_set_colour(instance->edge, colour);
}

__attribute__((minsize)) bool render_list_arc(struct render_list *list, const struct render_arc_style *style) {
    if (style->outer <= 0 || style->sweep == 0) {
        return true;
    }
    int32_t sweep = style->sweep < 0 ? -style->sweep : style->sweep;
    int32_t start = style->sweep < 0 ? style->start + style->sweep : style->start;
    struct render_area bounds = list_bounds(style->centre, style->centre, style->outer + render_subpixels);
    struct render_instance *instance = list_next(list, &bounds);
    if (instance == NULL) {
        return false;
    }
    struct list_vector centre = list_point(list, style->centre);
    const float extra[render_vector_size] = {centre.across, centre.down, list_pixels(style->outer), list_pixels(style->inner > 0 ? style->inner : 0)};
    const float radii[render_vector_size] = {list_diamond(turn_direction(start)), list_diamond(turn_direction(start + sweep)), part_of(sweep), 0.0f};
    fill_arc(instance, extra, radii, style->colour);
    return true;
}

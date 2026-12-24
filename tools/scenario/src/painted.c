#include <inttypes.h>
#include <stddef.h>
#include <string.h>

#include "core/frame/motion.h"
#include "core/draw/cpu.h"
#include "runner.h"
#include "tools/scenario/src/rest.h"

enum { painted_cap = 4096, content_prime = 16777619 };

static const float hundredths = 100;
static const float half = 0.5f;
static const float atlas_steps = 4096;

static int32_t rounded(float value) {
    return (int32_t)(value < 0 ? value - half : value + half);
}

static float lesser(float first, float second) {
    return first < second ? first : second;
}

static float greater(float first, float second) {
    return first > second ? first : second;
}

static struct render_instance room[painted_cap];
static struct render_list painted;

static bool textured(const struct render_instance *item) {
    return item->params[render_param_kind] == (float)render_kind_glyph;
}

static bool dump_numbers(FILE *file, const float *numbers, uint32_t count) {
    bool done = true;
    for (uint32_t i = 0; i < count && done; i++) {
        done = fprintf(file, "%" PRId32 " ", rounded(numbers[i] * hundredths)) > 0;
    }
    return done;
}

static bool dump_colour(FILE *file, const uint8_t *colour, char after) {
    return fprintf(file, "%02x%02x%02x%02x%c", colour[render_red], colour[render_green], colour[render_blue], colour[render_alpha], after) > 0;
}

static uint32_t folded(uint32_t content, const struct render_instance *item) {
    for (uint32_t i = 0; i < render_vector_size; i++) {
        content = (content ^ (uint32_t)rounded(item->extra[i] * atlas_steps)) * content_prime;
    }
    return (content ^ (uint32_t)rounded(item->params[render_param_picture])) * content_prime;
}

static void widen(struct render_instance *run, const struct render_instance *item) {
    for (uint32_t axis = render_left; axis <= render_top; axis++) {
        float start = lesser(run->rect[axis], item->rect[axis]);
        float end = greater(run->rect[axis] + run->rect[axis + render_width], item->rect[axis] + item->rect[axis + render_width]);
        run->rect[axis] = start;
        run->rect[axis + render_width] = end - start;
    }
}

static bool dump_item(FILE *file, uint32_t draw, const struct render_instance *item, uint32_t content) {
    static const float none[render_vector_size];
    bool glyph = textured(item);
    bool done = fprintf(file, "paint %u %" PRId32 " ", draw, rounded(item->params[render_param_kind])) > 0 && dump_numbers(file, item->rect, render_vector_size);
    done = done && dump_numbers(file, item->clip, render_vector_size);
    done = done && dump_colour(file, item->fill, ' ') && dump_colour(file, item->edge, ' ');
    done = done && dump_numbers(file, glyph ? none : item->radii, 1) && dump_numbers(file, glyph ? none : item->extra, render_vector_size);
    return done && dump_numbers(file, &item->params[render_param_border], 1) && fprintf(file, "%" PRIu32 "\n", content) > 0;
}

static bool dump_items(FILE *file, uint32_t draw) {
    bool done = true;
    for (uint32_t i = 0; i < painted.count && done; i++) {
        struct render_instance item = painted.items[i];
        uint32_t content = textured(&item) ? folded(1, &item) : 0;
        while (textured(&item) && i + 1 < painted.count && textured(&painted.items[i + 1])) {
            i++;
            widen(&item, &painted.items[i]);
            content = folded(content, &painted.items[i]);
        }
        done = dump_item(file, draw, &item, content);
    }
    return done;
}

static void paint_one(const JuiEngine *engine, const JuiDrawing *drawing) {
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    render_list_reset(&painted, room, painted_cap, &surface);
    struct paint_images pictures = {drawing->pictures, drawing->picture_count};
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    struct paint_target target = {{.list = &painted, .atlas = drawing->atlas}, jui_fonts_current(), (int32_t)(paint_scale_unit * scale / jui_scale_unit), pictures};
    uint32_t missing = paint_frame(&target, &engine->frame);
    (void)missing;
}

static bool dump_wake(FILE *file, const JuiEngine *engine) {
    uint64_t wake = jui_engine_wake_at(engine);
    if (wake == UINT64_MAX) {
        return fputs("wake none\n", file) >= 0;
    }
    return fprintf(file, "wake %" PRIu64 " %s\n", wake > engine->clock ? wake - engine->clock : 0, rest_cause(engine)) > 0;
}

bool runner_painted(FILE *file, JuiEngine *engine) {
    const JuiDrawing *drawing = runner_still_drawing();
    JuiFrame *frame = &engine->frame;
    JuiDraw first[] = {frame->draws[0], frame->draws[1]};
    JuiDraw way = {.kind = jui_draw_way, .style = jui_motion_full};
    uint32_t count = frame->draw_count;
    bool done = dump_wake(file, engine);
    for (uint32_t i = 0; i < count && done; i++) {
        JuiDraw draw = i < sizeof first / sizeof first[0] ? first[i] : frame->draws[i];
        way = draw.kind == jui_draw_way ? draw : way;
        frame->draws[0] = way;
        frame->draws[1] = draw;
        frame->draw_count = 2;
        paint_one(engine, drawing);
        done = dump_items(file, i);
    }
    memcpy(frame->draws, first, sizeof first);
    frame->draw_count = count;
    return done;
}

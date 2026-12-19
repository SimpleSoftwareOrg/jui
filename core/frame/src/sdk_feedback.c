#include "context.h"

#include "core/frame/motion.h"
#include "core/host/host.h"

enum {
    thirds = 3,
    halving_steps = 12,
    ripple_start_share = 5,
    wave_lengthening = 2,
    microseconds = 1000,
    corner_top_left = 1,
    corner_top_right = 2,
    corner_bottom_right = 4,
    corner_bottom_left = 8,
    root_bits = 32,
    halves = 2,
    wave_spread = 6
};

static const uint64_t whole_cubed = (uint64_t)jui_motion_whole * jui_motion_whole * jui_motion_whole;

static uint64_t bezier(uint64_t time, uint64_t first, uint64_t second) {
    uint64_t rest = jui_motion_whole - time;
    uint64_t sum = thirds * rest * rest * time * first + thirds * rest * time * time * second + time * time * time * jui_motion_whole;
    return sum / whole_cubed;
}

static uint64_t curve_time(uint64_t progress, uint64_t first, uint64_t second) {
    uint64_t low = 0;
    uint64_t high = jui_motion_whole;
    for (uint32_t step = 0; step < halving_steps; step++) {
        uint64_t middle = (low + high) / halves;
        if (bezier(middle, first, second) < progress) {
            low = middle;
        } else {
            high = middle;
        }
    }
    return high;
}

uint32_t jui_ease(uint32_t progress) {
    uint64_t bounded = progress < jui_motion_whole ? progress : jui_motion_whole;
    uint64_t time = curve_time(bounded, jui_host_token(sdk_token_motion_ease_x1), jui_host_token(sdk_token_motion_ease_x2));
    return jui_unsigned_of(bezier(time, jui_host_token(sdk_token_motion_ease_y1), jui_host_token(sdk_token_motion_ease_y2)));
}

uint32_t jui_motion_progress(uint64_t since, uint64_t now, uint64_t duration) {
    if (duration == 0 || now < since || now - since >= duration) {
        return jui_motion_whole;
    }
    return jui_unsigned_of((now - since) * jui_motion_whole / duration);
}

static uint64_t mid_duration(void) {
    return (uint64_t)jui_host_token(sdk_token_motion_duration) * microseconds;
}

static uint64_t fade_duration(uint32_t effect) {
    return effect == jui_effect_wave ? mid_duration() * wave_lengthening : mid_duration();
}

static bool fading(const JuiEngine *engine, uint32_t effect) {
    const JuiPress *press = &engine->focus.press;
    bool started = effect == jui_effect_wave ? press->clicked : press->up_at != press->down_at;
    return !press->held && started && jui_motion_progress(press->up_at, engine->clock, fade_duration(effect)) < jui_motion_whole;
}

bool jui_feedback_alive(const JuiEngine *engine) {
    const JuiPress *press = &engine->focus.press;
    uint32_t effect = jui_host_token(sdk_token_press_effect);
    if (!press->live || !press->shown || mid_duration() == 0 || effect == jui_effect_none) {
        return false;
    }
    bool growing = effect == jui_effect_ripple && jui_motion_progress(press->down_at, engine->clock, mid_duration()) < jui_motion_whole;
    return (press->held && growing) || fading(engine, effect);
}

static uint32_t faded(uint32_t level, uint32_t progress) {
    return level * (jui_motion_whole - jui_ease(progress)) / jui_motion_whole;
}

static void feedback_draw(JuiRect rect, uint32_t look, uint32_t alpha, uint32_t shape) {
    JuiBytes none = {0, 0};
    uint32_t level = (alpha < jui_feedback_byte ? alpha : jui_feedback_byte) << jui_feedback_alpha_shift;
    context_draw(jui_draw_feedback, rect, look | level | (shape < jui_feedback_byte ? shape : jui_feedback_byte) << jui_feedback_shape_shift, none);
}

static void wave(const JuiEngine *engine, SdkPoint point, SdkSize size) {
    uint32_t progress = jui_motion_progress(engine->focus.press.up_at, engine->clock, fade_duration(jui_effect_wave));
    uint32_t width = (wave_spread * jui_ease(progress) + jui_motion_whole - 1) / jui_motion_whole;
    uint32_t alpha = faded(jui_host_token(sdk_token_press_opacity), progress);
    if (!fading(engine, jui_effect_wave) || width == 0 || alpha == 0) {
        return;
    }
    uint32_t left = sdk_left(point) > width ? sdk_left(point) - width : 0;
    uint32_t top = sdk_top(point) > width ? sdk_top(point) - width : 0;
    SdkSize outer = sdk_size(sdk_left(point) + sdk_width(size) + width - left, sdk_top(point) + sdk_height(size) + width - top);
    feedback_draw((JuiRect){sdk_point(left, top), outer}, jui_effect_wave | sdk_token_color_primary << jui_feedback_ink_shift, alpha, width);
}

static uint32_t square_root(uint64_t value) {
    uint64_t root = 0;
    for (uint32_t bit = root_bits / halves; bit > 0; bit--) {
        uint64_t tried = root | (uint64_t)1 << (bit - 1);
        root = tried * tried <= value ? tried : root;
    }
    return jui_unsigned_of(root);
}

static uint32_t farthest(uint32_t place, uint32_t length) {
    return place > length - place ? place : length - place;
}

static uint32_t ripple_radius(const JuiEngine *engine, SdkSize size) {
    const JuiPress *press = &engine->focus.press;
    uint64_t across = farthest(sdk_left(press->point), sdk_width(size));
    uint64_t down = farthest(sdk_top(press->point), sdk_height(size));
    uint32_t reach = square_root(across * across + down * down);
    uint32_t start = reach / ripple_start_share;
    return start + (reach - start) * jui_ease(jui_motion_progress(press->down_at, engine->clock, mid_duration())) / jui_motion_whole;
}

static uint32_t ripple_alpha(const JuiEngine *engine) {
    uint32_t level = jui_host_token(sdk_token_press_opacity);
    if (engine->focus.press.held) {
        return level;
    }
    return fading(engine, jui_effect_ripple) ? faded(level, jui_motion_progress(engine->focus.press.up_at, engine->clock, mid_duration())) : 0;
}

static uint32_t span_start(uint32_t centre, uint32_t radius, uint32_t origin) {
    return centre > radius && centre - radius > origin ? centre - radius : origin;
}

static uint32_t span_end(uint32_t centre, uint32_t radius, uint32_t end) {
    return centre + radius < end ? centre + radius : end;
}

static uint32_t owned_corners(JuiRect node, JuiRect shape) {
    bool left = sdk_left(shape.point) == sdk_left(node.point);
    bool top = sdk_top(shape.point) == sdk_top(node.point);
    bool right = sdk_left(shape.point) + sdk_width(shape.size) == sdk_left(node.point) + sdk_width(node.size);
    bool bottom = sdk_top(shape.point) + sdk_height(shape.size) == sdk_top(node.point) + sdk_height(node.size);
    return (left && top ? corner_top_left : 0) | (right && top ? corner_top_right : 0) | (right && bottom ? corner_bottom_right : 0) |
           (left && bottom ? corner_bottom_left : 0);
}

static void ripple(const JuiEngine *engine, SdkPoint point, SdkSize size, uint32_t ink) {
    uint32_t alpha = ripple_alpha(engine);
    uint32_t radius = ripple_radius(engine, size);
    uint32_t left = sdk_left(point) + sdk_left(engine->focus.press.point);
    uint32_t top = sdk_top(point) + sdk_top(engine->focus.press.point);
    uint32_t start_x = span_start(left, radius, sdk_left(point));
    uint32_t start_y = span_start(top, radius, sdk_top(point));
    uint32_t end_x = span_end(left, radius, sdk_left(point) + sdk_width(size));
    uint32_t end_y = span_end(top, radius, sdk_top(point) + sdk_height(size));
    if (alpha == 0 || end_x <= start_x || end_y <= start_y) {
        return;
    }
    JuiRect rect = {sdk_point(start_x, start_y), sdk_size(end_x - start_x, end_y - start_y)};
    uint32_t corners = owned_corners((JuiRect){point, size}, rect) << jui_feedback_corner_shift;
    feedback_draw(rect, jui_effect_ripple | ink << jui_feedback_ink_shift | corners, alpha, radius);
}

static bool pressed_here(const JuiEngine *engine, SdkNode node) {
    const JuiPress *press = &engine->focus.press;
    return press->live && press->row == engine->frame.row[node] && press->item == engine->frame.item[node];
}

void sdk_feedback(SdkNode node, SdkPoint point, SdkSize size, uint32_t ink) {
    JuiEngine *engine = context_engine();
    if (!context_node(node) || !pressed_here(engine, node) || mid_duration() == 0) {
        return;
    }
    engine->focus.press.shown = true;
    uint32_t effect = jui_host_token(sdk_token_press_effect);
    if (effect == jui_effect_wave) {
        wave(engine, point, size);
    } else if (effect == jui_effect_ripple) {
        ripple(engine, point, size, ink);
    }
}

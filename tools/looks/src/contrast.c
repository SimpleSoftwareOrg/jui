#include "tools/looks/contrast.h"

#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum {
    channel_levels = 256,
    root_steps = 60,
    large_size = 24,
    large_strong_size = 19
};

static const double full_level = 255.0;
static const double root_power = 5.0;
static const double tenth_scale = 10.0;
static double linear[channel_levels];
static bool filled;

static double fifth_root(double value) {
    double root = 1.0;
    for (uint32_t step = 0; step < root_steps && value > 0.0; step++) {
        double fourth = root * root * root * root;
        root -= (fourth * root - value) / (root_power * fourth);
    }
    return value > 0.0 ? root : 0.0;
}

void looks_open(void) {
    for (uint32_t level = 0; level < channel_levels && !filled; level++) {
        double channel = level / full_level;
        double lifted = (channel + 0.055) / 1.055;
        linear[level] = channel <= 0.04045 ? channel / 12.92 : lifted * lifted * fifth_root(lifted * lifted);
    }
    filled = true;
}

static double luminance_part(double channel) {
    double clamped = channel < 0.0 ? 0.0 : (channel > full_level ? full_level : channel);
    uint32_t low = (uint32_t)clamped;
    uint32_t high = low + 1 < channel_levels ? low + 1 : low;
    double share = clamped - low;
    return linear[low] * (1.0 - share) + linear[high] * share;
}

static double luminance(LooksShade shade) {
    return 0.2126 * luminance_part(shade.red) + 0.7152 * luminance_part(shade.green) + 0.0722 * luminance_part(shade.blue);
}

uint32_t looks_ratio_tenths(LooksShade one, LooksShade other) {
    looks_open();
    double first = luminance(one) + 0.05;
    double second = luminance(other) + 0.05;
    double ratio = first > second ? first / second : second / first;
    return (uint32_t)(ratio * tenth_scale);
}

LooksShade looks_over(struct render_colour colour, LooksShade under) {
    double alpha = colour.alpha / full_level;
    LooksShade shade = {colour.red * alpha + under.red * (1.0 - alpha), colour.green * alpha + under.green * (1.0 - alpha),
                        colour.blue * alpha + under.blue * (1.0 - alpha)};
    return shade;
}

static uint32_t known_style(uint32_t style) {
    return (style & (sdk_text_masked - 1)) < sdk_style_count ? style & (sdk_text_masked - 1) : sdk_style_body;
}

bool looks_large(uint32_t style) {
    const struct paint_words *words = &paint_styles[known_style(style)];
    uint32_t size = jui_host_token(words->size) & UINT16_MAX;
    return size >= large_size || (words->strong && size >= large_strong_size);
}

uint32_t looks_wanted_tenths(uint32_t style) {
    return looks_large(style) ? looks_large_tenths : looks_text_tenths;
}

struct render_colour looks_ink(uint32_t style) {
    return paint_ink(style);
}

#include <stdio.h>
#include <string.h>

#include "core/frame/motion.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "render/paint/src/internal.h"
#include "theme/theme_axes.h"

enum {
    look_scale = paint_scale_unit,
    channel_levels = 256,
    root_steps = 60,
    focus_tenths = 30,
    text_tenths = 45,
    large_tenths = 30,
    large_size = 24,
    large_strong_size = 19,
    name_capacity = 160,
    known_cap = 64,
    theme_count = 2,
    state_count = 5,
    state_base = 0,
    state_hover = 1,
    state_pressed = 2,
    state_focused = 3,
    state_disabled = 4,
    tenths = 10,
    text_on_page = 1 << sdk_style_body | 1 << sdk_style_caption | 1 << sdk_style_strong | 1 << sdk_style_link | 1 << sdk_style_error,
    text_on_button = 1 << sdk_style_body | 1 << sdk_style_strong,
    text_on_item = text_on_button | 1 << sdk_style_caption | 1 << sdk_style_error,
    text_in_field = 1 << sdk_style_body | 1 << sdk_style_placeholder,
    text_on_primary = 1 << sdk_style_inverse,
    plain_text = 100
};

typedef struct {
    double red;
    double green;
    double blue;
} Shade;

typedef struct {
    Shade fill;
    Shade border;
    Shade text;
    bool outline;
} Look;

typedef struct {
    const char *name;
    uint32_t box;
    bool presses;
    uint32_t label;
    bool ripples;
} Control;

typedef struct {
    const char *name;
    uint32_t box;
    uint32_t styles;
    bool interactive;
} Ground;

typedef struct {
    const char *finding;
    uint32_t issue;
    bool used;
} Known;

static const char *const theme_names[theme_count] = {"ant", "material"};
static const char *const mode_names[JUI_THEME_MODE_COUNT] = {"light", "dark"};
static const char *const contrast_names[JUI_THEME_CONTRAST_COUNT] = {"normal", "high"};
static const char *const state_names[state_count] = {"base", "hover", "pressed", "focused", "disabled"};
static const char *const style_names[sdk_style_count] = {"body", "caption", "strong", "inverse", "placeholder", "link", "error"};

static const Control controls[] = {
    {"button", sdk_box_button, true, sdk_style_body, true},
    {"button_primary", sdk_box_button_primary, true, sdk_style_inverse, true},
    {"button_borderless", sdk_box_button_borderless, true, sdk_style_body, true},
    {"field", sdk_box_field, false, sdk_style_body, false},
    {"check_off", sdk_box_check_off, true, sdk_style_body, false},
    {"check_on", sdk_box_check_on, true, sdk_style_body, false},
    {"selection", sdk_box_selection, true, sdk_style_body, false},
};

static const Ground grounds[] = {
    {"surface", sdk_box_surface, text_on_page, false},
    {"card", sdk_box_card, text_on_page, false},
    {"button", sdk_box_button, text_on_button, true},
    {"button_borderless", sdk_box_button_borderless, text_on_item, true},
    {"field", sdk_box_field, text_in_field, true},
    {"selection", sdk_box_selection, text_on_button, true},
    {"button_primary", sdk_box_button_primary, text_on_primary, true},
};

static Known known[known_cap] = {
    {"material dark high selection: hover looks like base", 381, false},
    {"material * check_on: pressed looks like hover", 382, false},
    {"material * selection: pressed looks like hover", 382, false},
    {"ant * high button_primary: * looks like base", 384, false},
    {"ant * high check_on: * looks like base", 384, false},
    {"ant * focus ring: *", 385, false},
    {"ant * text placeholder on field*", 386, false},
    {"ant * text inverse on *", 386, false},
    {"ant * text link on *", 386, false},
    {"ant * text error on *", 386, false},
    {"material * high text * on selection*", 386, false},
    {0, 0, false},
};

static const double full_level = 255.0;
static const double root_power = 5.0;
static const double tenth_scale = 10.0;
static const double distinct_level = 8.0;
static double linear[channel_levels];
static char name[name_capacity];
static uint32_t findings;

static double fifth_root(double value) {
    double root = 1.0;
    for (uint32_t step = 0; step < root_steps && value > 0.0; step++) {
        double fourth = root * root * root * root;
        root -= (fourth * root - value) / (root_power * fourth);
    }
    return value > 0.0 ? root : 0.0;
}

static void fill_linear(void) {
    for (uint32_t level = 0; level < channel_levels; level++) {
        double channel = level / full_level;
        double lifted = (channel + 0.055) / 1.055;
        linear[level] = channel <= 0.04045 ? channel / 12.92 : lifted * lifted * fifth_root(lifted * lifted);
    }
}

static double luminance_part(double channel) {
    double clamped = channel < 0.0 ? 0.0 : (channel > full_level ? full_level : channel);
    uint32_t low = (uint32_t)clamped;
    uint32_t high = low + 1 < channel_levels ? low + 1 : low;
    double share = clamped - low;
    return linear[low] * (1.0 - share) + linear[high] * share;
}

static double luminance(Shade shade) {
    return 0.2126 * luminance_part(shade.red) + 0.7152 * luminance_part(shade.green) + 0.0722 * luminance_part(shade.blue);
}

static uint32_t ratio_tenths(Shade one, Shade other) {
    double first = luminance(one) + 0.05;
    double second = luminance(other) + 0.05;
    double ratio = first > second ? first / second : second / first;
    return (uint32_t)(ratio * tenth_scale);
}

static Shade over(struct render_colour colour, Shade under) {
    double alpha = colour.alpha / full_level;
    Shade shade = {colour.red * alpha + under.red * (1.0 - alpha), colour.green * alpha + under.green * (1.0 - alpha),
                   colour.blue * alpha + under.blue * (1.0 - alpha)};
    return shade;
}

static Shade background(void) {
    Shade black = {0.0, 0.0, 0.0};
    return over(paint_colour(sdk_token_color_background), black);
}

static uint32_t variants_of(uint32_t state) {
    static const uint32_t bits[state_count] = {0, sdk_variant_hover, sdk_variant_pressed, sdk_variant_focused, sdk_variant_disabled};
    return bits[state];
}

static Look look_of(uint32_t box, uint32_t variants, uint32_t label) {
    uint32_t shown = box | variants << sdk_variant_shift;
    struct render_box_style style = paint_box_style(shown, look_scale);
    struct render_area area = {0, 0, 1, 1};
    struct render_box_style ring = style;
    Shade under = background();
    uint32_t ink = (variants & sdk_variant_disabled) != 0 ? label | sdk_text_disabled : label;
    Look look = {over(style.fill, under), over(style.border, over(style.fill, under)), over(paint_text_colour(ink), over(style.fill, under)),
                 paint_outline(shown, look_scale, &area, &ring)};
    if (style.border_width == 0) {
        look.border = look.fill;
    }
    return look;
}

static Look rippled(Look look, uint32_t label) {
    if (jui_host_token(sdk_token_press_effect) != jui_effect_ripple) {
        return look;
    }
    struct render_colour ink = paint_colour(label == sdk_style_inverse ? sdk_token_color_text_inverse : sdk_token_color_text);
    ink.alpha = paint_rgba(ink.alpha * jui_host_token(sdk_token_press_opacity) / jui_feedback_byte).alpha;
    bool borderless = memcmp(&look.border, &look.fill, sizeof look.fill) == 0;
    look.fill = over(ink, look.fill);
    look.border = borderless ? look.fill : look.border;
    return look;
}

static double step_between(Shade one, Shade other) {
    double red = one.red > other.red ? one.red - other.red : other.red - one.red;
    double green = one.green > other.green ? one.green - other.green : other.green - one.green;
    double blue = one.blue > other.blue ? one.blue - other.blue : other.blue - one.blue;
    double most = red > green ? red : green;
    return most > blue ? most : blue;
}

static bool same_look(Look one, Look other) {
    bool fill = step_between(one.fill, other.fill) < distinct_level;
    bool border = step_between(one.border, other.border) < distinct_level;
    bool text = step_between(one.text, other.text) < distinct_level;
    return fill && border && text && one.outline == other.outline;
}

static bool matches(const char *pattern, const char *text) {
    const char *star = 0;
    const char *resume = text;
    while (*text != 0) {
        if (*pattern == '*') {
            star = pattern++;
            resume = text;
        } else if (*pattern == *text) {
            pattern++;
            text++;
        } else if (star != 0) {
            pattern = star + 1;
            text = ++resume;
        } else {
            return false;
        }
    }
    while (*pattern == '*') {
        pattern++;
    }
    return *pattern == 0;
}

static bool excused(const char *finding) {
    bool found = false;
    for (uint32_t i = 0; i < known_cap && known[i].finding != 0; i++) {
        if (matches(known[i].finding, finding)) {
            known[i].used = true;
            found = true;
        }
    }
    return found;
}

static void report(ctest_t *test, const char *finding) {
    if (!excused(finding)) {
        findings++;
        printf("looks: %s\n", finding);
        CHECK(test, false);
    }
}

static bool compared(const Control *control, uint32_t one, uint32_t other) {
    bool pressing = one == state_pressed || other == state_pressed;
    return !pressing || control->presses;
}

static void states_differ(ctest_t *test, const char *where, const Control *control) {
    static Look looks[state_count];
    for (uint32_t state = 0; state < state_count; state++) {
        looks[state] = look_of(control->box, variants_of(state), control->label);
        looks[state] = state == state_pressed && control->ripples ? rippled(looks[state], control->label) : looks[state];
    }
    for (uint32_t one = 0; one < state_count; one++) {
        for (uint32_t other = one + 1; other < state_count; other++) {
            if (compared(control, one, other) && same_look(looks[one], looks[other])) {
                int written = snprintf(name, sizeof name, "%s %s: %s looks like %s", where, control->name, state_names[other], state_names[one]);
                report(test, written > 0 ? name : "?");
            }
        }
    }
}

static void selection_differs(ctest_t *test, const char *where) {
    static Look plain;
    static Look chosen;
    static Look unchecked;
    static Look checked;
    plain = look_of(sdk_box_button_borderless, 0, sdk_style_body);
    chosen = look_of(sdk_box_selection, 0, sdk_style_body);
    unchecked = look_of(sdk_box_check_off, 0, sdk_style_body);
    checked = look_of(sdk_box_check_on, 0, sdk_style_body);
    if (same_look(plain, chosen)) {
        int written = snprintf(name, sizeof name, "%s selection: selected looks like unselected", where);
        report(test, written > 0 ? name : "?");
    }
    if (same_look(unchecked, checked)) {
        int written = snprintf(name, sizeof name, "%s check: on looks like off", where);
        report(test, written > 0 ? name : "?");
    }
}

static void focus_visible(ctest_t *test, const char *where) {
    Shade ring = over(paint_colour(sdk_token_color_focus), background());
    uint32_t ratio = ratio_tenths(ring, background());
    if (ratio < focus_tenths) {
        int written = snprintf(name, sizeof name, "%s focus ring: %u.%u:1 against the background, under 3:1", where, ratio / tenths,
                               ratio % tenths);
        report(test, written > 0 ? name : "?");
    }
}

static bool large(uint32_t style) {
    uint32_t size = jui_host_token(paint_styles[style].size) & UINT16_MAX;
    return size >= large_size || (paint_styles[style].strong && size >= large_strong_size);
}

static void text_on(ctest_t *test, const char *where, uint32_t style, const char *ground, Shade under) {
    Shade ink = over(paint_colour(paint_styles[style].colour), under);
    uint32_t ratio = ratio_tenths(ink, under);
    uint32_t wanted = large(style) ? large_tenths : text_tenths;
    if (ratio < wanted) {
        int written = snprintf(name, sizeof name, "%s text %s on %s: %u.%u:1, under %u.%u:1", where, style_names[style], ground,
                               ratio / tenths, ratio % tenths, wanted / tenths, wanted % tenths);
        report(test, written > 0 ? name : "?");
    }
}

static void text_contrast(ctest_t *test, const char *where) {
    static char label[name_capacity];
    for (uint32_t ground = 0; ground < sizeof grounds / sizeof grounds[0]; ground++) {
        uint32_t last = grounds[ground].interactive ? state_pressed : state_base;
        for (uint32_t state = state_base; state <= last; state++) {
            Look look = look_of(grounds[ground].box, variants_of(state), sdk_style_body);
            int written = snprintf(label, sizeof label, "%s%s%s", grounds[ground].name, state == state_base ? "" : " ",
                                   state == state_base ? "" : state_names[state]);
            for (uint32_t style = 0; style < sdk_style_count && written > 0; style++) {
                if ((grounds[ground].styles & 1u << style) != 0) {
                    text_on(test, where, style, label, look.fill);
                }
            }
        }
    }
}

static void lint(ctest_t *test, uint32_t theme, uint32_t mode, uint32_t contrast) {
    static char where[name_capacity];
    bool set = jui_host_preferences(mode, contrast, 0, plain_text) &&
               jui_host_theme(theme, mode, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK(test, set);
    int written = snprintf(where, sizeof where, "%s %s %s", theme_names[theme], mode_names[mode], contrast_names[contrast]);
    if (!set || written <= 0) {
        return;
    }
    for (uint32_t control = 0; control < sizeof controls / sizeof controls[0]; control++) {
        states_differ(test, where, &controls[control]);
    }
    selection_differs(test, where);
    focus_visible(test, where);
    text_contrast(test, where);
}

static void every_theme_keeps_its_looks(ctest_t *test) {
    fill_linear();
    findings = 0;
    for (uint32_t theme = 0; theme < theme_count; theme++) {
        for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
            for (uint32_t contrast = 0; contrast < JUI_THEME_CONTRAST_COUNT; contrast++) {
                lint(test, theme, mode, contrast);
            }
        }
    }
    for (uint32_t i = 0; i < known_cap && known[i].finding != 0; i++) {
        if (!known[i].used) {
            printf("looks: fixed, remove the known entry of #%u: %s\n", known[i].issue, known[i].finding);
            CHECK(test, false);
        }
    }
    printf("looks: %u findings outside the known list\n", findings);
}

static void contrast_ratios_follow_wcag(ctest_t *test) {
    fill_linear();
    Shade white = {255.0, 255.0, 255.0};
    Shade black = {0.0, 0.0, 0.0};
    Shade grey = {118.0, 118.0, 118.0};
    CHECK_EQ_U64(test, ratio_tenths(white, black), 210);
    CHECK_EQ_U64(test, ratio_tenths(grey, white), 45);
}

CTEST_SUITE("looks", {"contrast_ratios_follow_wcag", contrast_ratios_follow_wcag},
            {"every_theme_keeps_its_looks", every_theme_keeps_its_looks})

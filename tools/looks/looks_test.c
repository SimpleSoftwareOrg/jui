#include <stdio.h>
#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "render/paint/src/internal.h"
#include "theme/theme_axes.h"
#include "tools/looks/contrast.h"

enum {
    look_scale = paint_scale_unit,
    name_capacity = 160,
    known_cap = 64,
    theme_count = 2,
    state_count = 5,
    state_base = 0,
    state_hover = 1,
    state_pressed = 2,
    state_focused = 3,
    state_disabled = 4,
    text_on_page = 1 << sdk_style_body | 1 << sdk_style_caption | 1 << sdk_style_strong | 1 << sdk_style_link | 1 << sdk_style_error,
    text_on_button = 1 << sdk_style_body | 1 << sdk_style_strong,
    text_on_item = text_on_button | 1 << sdk_style_caption | 1 << sdk_style_error,
    text_in_field = 1 << sdk_style_body | 1 << sdk_style_placeholder,
    text_on_primary = 1 << sdk_style_inverse,
    plain_text = 100
};

typedef struct {
    LooksShade fill;
    LooksShade border;
    LooksShade text;
    bool outline;
} Look;

typedef struct {
    const char *name;
    uint32_t box;
    bool presses;
    uint32_t label;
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
    {"button", sdk_box_button, true, sdk_style_body},
    {"button_primary", sdk_box_button_primary, true, sdk_style_inverse},
    {"button_borderless", sdk_box_button_borderless, true, sdk_style_body},
    {"field", sdk_box_field, false, sdk_style_body},
    {"check_off", sdk_box_check_off, true, sdk_style_body},
    {"check_on", sdk_box_check_on, true, sdk_style_body},
    {"selection", sdk_box_selection, true, sdk_style_body},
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
    {"ant * text error on button_borderless *", 386, false},
    {"material * high text * on selection *", 386, false},
    {"material *: pressed looks like hover", 382, false},
    {0, 0, false},
};

static const double distinct_level = 8.0;
static char name[name_capacity];
static uint32_t findings;

static LooksShade background(void) {
    LooksShade black = {0.0, 0.0, 0.0};
    return looks_over(paint_colour(sdk_token_color_background), black);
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
    LooksShade under = background();
    uint32_t ink = (variants & sdk_variant_disabled) != 0 ? label | sdk_text_disabled : label;
    Look look = {looks_over(style.fill, under), looks_over(style.border, looks_over(style.fill, under)),
                 looks_over(paint_text_colour(ink), looks_over(style.fill, under)), paint_outline(shown, look_scale, &area, &ring)};
    if (style.border_width == 0) {
        look.border = look.fill;
    }
    return look;
}

static double step_between(LooksShade one, LooksShade other) {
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
    plain = look_of(sdk_box_button_borderless, 0, sdk_style_body);
    chosen = look_of(sdk_box_selection, 0, sdk_style_body);
    if (same_look(plain, chosen)) {
        int written = snprintf(name, sizeof name, "%s selection: selected looks like unselected", where);
        report(test, written > 0 ? name : "?");
    }
}

static void checked_differs(ctest_t *test, const char *where, uint32_t variants, const char *state) {
    static Look unchecked;
    static Look checked;
    unchecked = look_of(sdk_box_check_off, variants, sdk_style_body);
    checked = look_of(sdk_box_check_on, variants, sdk_style_body);
    if (same_look(unchecked, checked)) {
        int written = snprintf(name, sizeof name, "%s check: %son looks like %soff", where, state, state);
        report(test, written > 0 ? name : "?");
    }
}

static void focus_visible(ctest_t *test, const char *where) {
    LooksShade ring = looks_over(paint_colour(sdk_token_color_focus), background());
    uint32_t ratio = looks_ratio_tenths(ring, background());
    if (ratio < looks_focus_tenths) {
        int written = snprintf(name, sizeof name, "%s focus ring: %u.%u:1 against the background, under 3:1", where, ratio / looks_tenths,
                               ratio % looks_tenths);
        report(test, written > 0 ? name : "?");
    }
}

static void text_on(ctest_t *test, const char *where, uint32_t style, const char *ground, LooksShade under) {
    LooksShade ink = looks_over(looks_ink(style), under);
    uint32_t ratio = looks_ratio_tenths(ink, under);
    uint32_t wanted = looks_wanted_tenths(style);
    if (ratio < wanted) {
        int written = snprintf(name, sizeof name, "%s text %s on %s: %u.%u:1, under %u.%u:1", where, style_names[style], ground,
                               ratio / looks_tenths, ratio % looks_tenths, wanted / looks_tenths, wanted % looks_tenths);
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
    checked_differs(test, where, 0, "");
    checked_differs(test, where, sdk_variant_disabled, "disabled ");
    focus_visible(test, where);
    text_contrast(test, where);
}

static void every_theme_keeps_its_looks(ctest_t *test) {
    looks_open();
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
    looks_open();
    LooksShade white = {255.0, 255.0, 255.0};
    LooksShade black = {0.0, 0.0, 0.0};
    LooksShade grey = {118.0, 118.0, 118.0};
    CHECK_EQ_U64(test, looks_ratio_tenths(white, black), 210);
    CHECK_EQ_U64(test, looks_ratio_tenths(grey, white), 45);
}

CTEST_SUITE("looks", {"contrast_ratios_follow_wcag", contrast_ratios_follow_wcag},
            {"every_theme_keeps_its_looks", every_theme_keeps_its_looks})

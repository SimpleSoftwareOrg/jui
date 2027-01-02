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
    theme_count = 3,
    state_count = 5,
    state_base = 0,
    state_hover = 1,
    state_pressed = 2,
    state_focused = 3,
    state_disabled = 4,
    text_on_page = 1 << sdk_style_body | 1 << sdk_style_caption | 1 << sdk_style_strong | 1 << sdk_style_link | 1 << sdk_style_error |
                   1 << sdk_style_code | 1 << sdk_style_added | 1 << sdk_style_removed | 1 << sdk_style_heading | 1 << sdk_style_note |
                   1 << sdk_style_title | 1 << sdk_style_heading_error | 1 << sdk_style_quiet | 1 << sdk_style_figure,
    text_on_button = 1 << sdk_style_body | 1 << sdk_style_strong,
    text_on_item = text_on_button | 1 << sdk_style_caption | 1 << sdk_style_error | 1 << sdk_style_note,
    text_on_borderless = text_on_item | 1 << sdk_style_borderless | 1 << sdk_style_quiet,
    text_on_mark = 1 << sdk_style_chosen | 1 << sdk_style_chosen_caption,
    text_in_field = 1 << sdk_style_body | 1 << sdk_style_placeholder,
    text_on_primary = 1 << sdk_style_inverse,
    red = sdk_variant_error << sdk_variant_shift,
    every_tone = 1 << sdk_tone_quiet | 1 << sdk_tone_accent | 1 << sdk_tone_success | 1 << sdk_tone_warning | 1 << sdk_tone_error,
    plain_text = 100,
    ink_tenths = 70,
    alpha_mask = 255
};

typedef struct {
    LooksShade fill;
    LooksShade border;
    bool outline;
} Look;

typedef struct {
    const char *name;
    uint32_t box;
    bool presses;
} Control;

typedef struct {
    const char *name;
    uint32_t box;
    uint32_t styles;
    uint32_t tones;
    bool interactive;
} Ground;

typedef struct {
    const char *finding;
    uint32_t issue;
    bool used;
} Known;

static const char *const theme_names[theme_count] = {"ant", "material", "work"};
static const bool neutral_text_buttons[theme_count] = {true, false, true};
static const char *const mode_names[JUI_THEME_MODE_COUNT] = {"light", "dark"};
static const char *const contrast_names[JUI_THEME_CONTRAST_COUNT] = {"normal", "high"};
static const char *const state_names[state_count] = {"base", "hover", "pressed", "focused", "disabled"};
static const char *const style_names[sdk_style_count] = {"body", "caption", "strong", "inverse", "placeholder", "link", "error", "borderless", "code",
                                                         "added", "removed", "heading", "note", "title", "heading_error", "chosen", "chosen_caption", "badge", "quiet", "page",
                                                         "figure"};
static const char *const tone_names[sdk_tone_count] = {"plain", "quiet", "accent", "success", "warning", "error", "on_error"};

static const Control controls[] = {
    {"button", sdk_box_button, true},
    {"button_primary", sdk_box_button_primary, true},
    {"button_borderless", sdk_box_button_borderless, true},
    {"button_red", sdk_box_button | red, true},
    {"button_primary_red", sdk_box_button_primary | red, true},
    {"field", sdk_box_field, false},
    {"check_off", sdk_box_check_off, true},
    {"check_on", sdk_box_check_on, true},
    {"check_mark", sdk_box_check_mark, true},
    {"check_mixed", sdk_box_check_mixed, true},
    {"radio_off", sdk_box_radio_off, true},
    {"radio_on", sdk_box_radio_on, true},
    {"selection", sdk_box_selection, true},
};

static const Ground grounds[] = {
    {"surface", sdk_box_surface, text_on_page | text_on_mark, every_tone, false},
    {"card", sdk_box_card, text_on_page, every_tone, false},
    {"popup", sdk_box_popup, text_on_item, every_tone, false},
    {"button", sdk_box_button, text_on_button | 1 << sdk_style_link, 0, true},
    {"button_borderless", sdk_box_button_borderless, text_on_borderless, every_tone, true},
    {"field", sdk_box_field, text_in_field, 0, true},
    {"selection", sdk_box_selection, text_on_button, 0, true},
    {"button_primary", sdk_box_button_primary, text_on_primary, 0, true},
    {"button_red", sdk_box_button | red, 0, 1 << sdk_tone_error, true},
    {"button_borderless_red", sdk_box_button_borderless | red, 0, 1 << sdk_tone_error, true},
    {"button_primary_red", sdk_box_button_primary | red, 0, 1 << sdk_tone_on_error, true},
    {"mark", sdk_box_mark, text_on_mark, 0, false},
    {"mark_sign", sdk_box_mark_sign, text_on_mark, 0, false},
    {"page", sdk_box_page, 1 << sdk_style_page, 0, false},
    {"item", sdk_box_item, text_on_button | text_on_mark, 0, true},
};

static const Ground row_grounds[] = {
    {"page", sdk_box_surface, 0, 0, false},
    {"card", sdk_box_card, 0, 0, false},
    {"popup", sdk_box_popup, 0, 0, false},
};

static Known known[known_cap] = {
    {"* selection: * looks like *", 381, false},
    {"*: pressed looks like hover", 382, false},
    {"*: disabled looks like base", 383, false},
    {"ant light normal text inverse on button_primary: *", 525, false},
    {"ant * normal text inverse on button_primary hover: *", 525, false},
    {"ant * normal text link on *: *", 525, false},
    {"ant * normal text accent on *: *", 525, false},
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

static Look look_of(uint32_t box, uint32_t variants) {
    uint32_t shown = box | variants << sdk_variant_shift;
    struct render_box_style style = paint_box_style(shown, look_scale);
    struct render_area area = {0, 0, 1, 1};
    struct render_box_style ring = style;
    LooksShade under = background();
    Look look = {looks_over(style.fill, under), looks_over(style.border, looks_over(style.fill, under)), paint_outline(shown, look_scale, &area, &ring)};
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
    return fill && border && one.outline == other.outline;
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
        looks[state] = look_of(control->box, variants_of(state));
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

static void looks_differ(ctest_t *test, const char *where, const uint32_t *boxes, const char *said) {
    static Look looks[2];
    looks[0] = look_of(boxes[0], 0);
    looks[1] = look_of(boxes[1], 0);
    if (same_look(looks[0], looks[1])) {
        int written = snprintf(name, sizeof name, "%s %s", where, said);
        report(test, written > 0 ? name : "?");
    }
}

static void selection_differs(ctest_t *test, const char *where) {
    static const uint32_t pairs[][2] = {{sdk_box_button_borderless, sdk_box_selection}, {sdk_box_item, sdk_box_mark}, {sdk_box_check_off, sdk_box_check_on}, {sdk_box_surface, sdk_box_page}};
    looks_differ(test, where, pairs[0], "selection: selected looks like unselected");
    looks_differ(test, where, pairs[1], "mark: the current item looks like the others");
    looks_differ(test, where, pairs[2], "check: on looks like off");
    looks_differ(test, where, pairs[3], "page: the current page looks like the others");
    CHECK(test, paint_box_style(sdk_box_page, look_scale).radii[0] == paint_box_style(sdk_box_field, look_scale).radii[0]);
}

static void text_button_stands_out(ctest_t *test, const char *where) {
    Look resting = look_of(sdk_box_button_borderless, 0);
    Look page = look_of(sdk_box_surface, 0);
    LooksShade label = looks_over(looks_ink(sdk_style_borderless), resting.fill);
    LooksShade text = looks_over(looks_ink(sdk_style_body), page.fill);
    if (same_look(resting, page) && step_between(label, text) < distinct_level) {
        int written = snprintf(name, sizeof name, "%s button_borderless: rests like plain text", where);
        report(test, written > 0 ? name : "?");
    }
}

static bool casts_shadow(void) {
    JuiHostShadow layer;
    bool seen = false;
    for (uint32_t i = 0; jui_host_shadow(i, &layer); i++) {
        seen = seen || (layer.colour & alpha_mask) != 0;
    }
    return seen;
}

static void ink_reads_on_white(ctest_t *test, const char *where) {
    LooksShade white = looks_over(paint_rgba(UINT32_MAX), background());
    uint32_t ratio = looks_ratio_tenths(looks_over(paint_box_style(sdk_box_ink, look_scale).fill, white), white);
    if (ratio < ink_tenths) {
        int written = snprintf(name, sizeof name, "%s ink: %u.%u:1 on white, under 7:1", where, ratio / looks_tenths, ratio % looks_tenths);
        report(test, written > 0 ? name : "?");
    }
}

static void popup_lifts(ctest_t *test, const char *where) {
    Look popup = look_of(sdk_box_popup, 0);
    Look card = look_of(sdk_box_card, 0);
    if (step_between(popup.fill, card.fill) < distinct_level && !casts_shadow()) {
        int written = snprintf(name, sizeof name, "%s popup: no shadow, and its fill looks like a card's", where);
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

static const char *ink_name(uint32_t style) {
    uint32_t tone = style >> sdk_text_tone_shift;
    return tone != sdk_tone_plain ? tone_names[tone] : style_names[style];
}

static void text_on(ctest_t *test, const char *where, uint32_t style, const char *ground, LooksShade under) {
    LooksShade ink = looks_over(looks_ink(style), under);
    uint32_t ratio = looks_ratio_tenths(ink, under);
    uint32_t wanted = looks_wanted_tenths(style);
    if (ratio < wanted) {
        int written = snprintf(name, sizeof name, "%s text %s on %s: %u.%u:1, under %u.%u:1", where, ink_name(style), ground,
                               ratio / looks_tenths, ratio % looks_tenths, wanted / looks_tenths, wanted % looks_tenths);
        report(test, written > 0 ? name : "?");
    }
}

typedef struct {
    const char *label;
    LooksShade fill;
} Under;

static void tones_on(ctest_t *test, const char *where, const Ground *ground, Under under) {
    for (uint32_t tone = 0; tone < sdk_tone_count; tone++) {
        if ((ground->tones & 1u << tone) != 0) {
            text_on(test, where, tone << sdk_text_tone_shift, under.label, under.fill);
        }
    }
}

static void text_contrast(ctest_t *test, const char *where) {
    static char label[name_capacity];
    for (uint32_t ground = 0; ground < sizeof grounds / sizeof grounds[0]; ground++) {
        uint32_t last = grounds[ground].interactive ? state_pressed : state_base;
        for (uint32_t state = state_base; state <= last; state++) {
            Look look = look_of(grounds[ground].box, variants_of(state));
            int written = snprintf(label, sizeof label, "%s%s%s", grounds[ground].name, state == state_base ? "" : " ",
                                   state == state_base ? "" : state_names[state]);
            for (uint32_t style = 0; style < sdk_style_count && written > 0; style++) {
                if ((grounds[ground].styles & 1u << style) != 0) {
                    text_on(test, where, style, label, look.fill);
                }
            }
            tones_on(test, where, &grounds[ground], (Under){label, look.fill});
        }
    }
}

static void row_words_under_pointer(ctest_t *test, const char *where, Under under) {
    for (uint32_t style = 0; style < sdk_style_count; style++) {
        if ((text_on_page & 1u << style) != 0) {
            text_on(test, where, style, under.label, under.fill);
        }
    }
    for (uint32_t tone = 0; tone < sdk_tone_count; tone++) {
        if ((every_tone & 1u << tone) != 0) {
            text_on(test, where, tone << sdk_text_tone_shift, under.label, under.fill);
        }
    }
}

static void rows_under_pointer(ctest_t *test, const char *where) {
    static char label[name_capacity];
    for (uint32_t ground = 0; ground < sizeof row_grounds / sizeof row_grounds[0]; ground++) {
        LooksShade rest = look_of(row_grounds[ground].box, 0).fill;
        LooksShade row = looks_over(paint_box_style(sdk_box_item | sdk_variant_hover << sdk_variant_shift, look_scale).fill, rest);
        int written = snprintf(label, sizeof label, "row under the pointer on %s", row_grounds[ground].name);
        if (written > 0) {
            row_words_under_pointer(test, where, (Under){label, row});
        }
    }
}

__attribute__((noinline)) static void lint(ctest_t *test, uint32_t theme, uint32_t mode, uint32_t contrast) {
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
    if (!neutral_text_buttons[theme]) {
        text_button_stands_out(test, where);
    }
    focus_visible(test, where);
    popup_lifts(test, where);
    ink_reads_on_white(test, where);
    text_contrast(test, where);
    rows_under_pointer(test, where);
}

__attribute__((noinline)) static void known_entries_are_used(ctest_t *test) {
    for (uint32_t i = 0; i < known_cap && known[i].finding != 0; i++) {
        if (!known[i].used) {
            printf("looks: fixed, remove the known entry of #%u: %s\n", known[i].issue, known[i].finding);
            CHECK(test, false);
        }
    }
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
    known_entries_are_used(test);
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

#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "theme/theme.h"

#include <stddef.h>
#include <string.h>

enum {
    advance_body = 8,
    advance_caption = 7,
    line_body = 22,
    line_caption = 20,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    space_byte = ' ',
    source_metric = 0,
    source_colour = 1,
    source_inset = 2,
    halves = 2
};

typedef struct {
    uint32_t kind;
    uint32_t slot;
} TokenSource;

static const TokenSource token_sources[sdk_token_count] = {
    [sdk_token_gap] = {source_metric, JUI_THEME_METRIC_MARGIN_XS},
    [sdk_token_padding] = {source_metric, JUI_THEME_METRIC_PADDING_SM},
    [sdk_token_control_height] = {source_metric, JUI_THEME_METRIC_CONTROL_HEIGHT},
    [sdk_token_control_padding] = {source_inset, JUI_THEME_METRIC_PADDING_CONTENT_HORIZONTAL},
    [sdk_token_radius] = {source_metric, JUI_THEME_METRIC_BORDER_RADIUS},
    [sdk_token_border_width] = {source_metric, JUI_THEME_METRIC_LINE_WIDTH},
    [sdk_token_font_size_body] = {source_metric, JUI_THEME_METRIC_FONT_SIZE},
    [sdk_token_font_size_caption] = {source_metric, JUI_THEME_METRIC_FONT_SIZE_SM},
    [sdk_token_line_height_body] = {source_metric, JUI_THEME_METRIC_FONT_HEIGHT},
    [sdk_token_line_height_caption] = {source_metric, JUI_THEME_METRIC_FONT_HEIGHT_SM},
    [sdk_token_divider_thickness] = {source_metric, JUI_THEME_METRIC_LINE_WIDTH},
    [sdk_token_check_size] = {source_metric, JUI_THEME_METRIC_CONTROL_INTERACTIVE_SIZE},
    [sdk_token_icon_size] = {source_metric, JUI_THEME_METRIC_SIZE},
    [sdk_token_card_padding] = {source_metric, JUI_THEME_METRIC_PADDING_LG},
    [sdk_token_focus_width] = {source_metric, JUI_THEME_METRIC_CONTROL_OUTLINE_WIDTH},
    [sdk_token_caret_width] = {source_metric, JUI_THEME_METRIC_LINE_WIDTH},
    [sdk_token_color_text] = {source_colour, JUI_THEME_COLOUR_TEXT},
    [sdk_token_color_text_secondary] = {source_colour, JUI_THEME_COLOUR_TEXT_SECONDARY},
    [sdk_token_color_text_inverse] = {source_colour, JUI_THEME_COLOUR_TEXT_LIGHT_SOLID},
    [sdk_token_color_text_placeholder] = {source_colour, JUI_THEME_COLOUR_TEXT_PLACEHOLDER},
    [sdk_token_color_primary] = {source_colour, JUI_THEME_COLOUR_PRIMARY},
    [sdk_token_color_primary_hover] = {source_colour, JUI_THEME_COLOUR_PRIMARY_HOVER},
    [sdk_token_color_primary_active] = {source_colour, JUI_THEME_COLOUR_PRIMARY_ACTIVE},
    [sdk_token_color_border] = {source_colour, JUI_THEME_COLOUR_BORDER},
    [sdk_token_color_background] = {source_colour, JUI_THEME_COLOUR_BG_LAYOUT},
    [sdk_token_color_container] = {source_colour, JUI_THEME_COLOUR_BG_CONTAINER},
    [sdk_token_color_fill_hover] = {source_colour, JUI_THEME_COLOUR_FILL_TERTIARY},
    [sdk_token_color_divider] = {source_colour, JUI_THEME_COLOUR_SPLIT},
    [sdk_token_color_focus] = {source_colour, JUI_THEME_COLOUR_CONTROL_OUTLINE},
    [sdk_token_color_selection] = {source_colour, JUI_THEME_COLOUR_PRIMARY_BG_HOVER},
};

static jui_theme_mode selected;
static bool chosen;


static uint32_t advance_of(uint32_t style) {
    return style == sdk_style_caption ? advance_caption : advance_body;
}

static uint32_t line_of(uint32_t style) {
    return style == sdk_style_caption ? line_caption : line_body;
}

static bool starts_code_point(uint8_t byte) {
    return (byte & continuation_mask) != continuation_mark;
}

static uint32_t word_width(JuiBytes text, uint32_t *offset, uint32_t advance) {
    uint32_t width = 0;
    while (*offset < text.length && text.bytes[*offset] != space_byte) {
        width += starts_code_point(text.bytes[*offset]) ? advance : 0;
        *offset += 1;
    }
    return width;
}

SdkSize jui_host_text_size(JuiBytes text, uint32_t style, uint32_t max_width) {
    uint32_t advance = advance_of(style);
    uint32_t lines = 1;
    uint32_t line = 0;
    uint32_t widest = 0;
    uint32_t offset = 0;
    while (offset < text.length) {
        uint32_t gap = line > 0 ? advance : 0;
        uint32_t word = word_width(text, &offset, advance);
        bool wraps = max_width > 0 && line > 0 && line + gap + word > max_width;
        lines += wraps ? 1 : 0;
        line = wraps ? word : line + gap + word;
        widest = line > widest ? line : widest;
        offset += offset < text.length ? 1 : 0;
    }
    return sdk_size(widest, lines * line_of(style));
}

uint32_t jui_host_text_offset(JuiBytes text, uint32_t style, uint32_t index) {
    uint32_t points = 0;
    for (uint32_t offset = 0; offset < text.length && points < index; offset++) {
        points += starts_code_point(text.bytes[offset]) ? 1 : 0;
    }
    return points * advance_of(style);
}

uint32_t jui_host_text_index(JuiBytes text, uint32_t style, uint32_t offset) {
    uint32_t advance = advance_of(style);
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < text.length; byte++) {
        points += starts_code_point(text.bytes[byte]) ? 1 : 0;
    }
    uint32_t index = (offset + advance / halves) / advance;
    return index < points ? index : points;
}

static jui_theme_request current = {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE, 0, 0, JUI_THEME_SCALE_PERCENT_MIN};

static bool select_request(const jui_theme_request *request) {
    jui_theme_mode found;
    bool done = jui_theme_select(request, &found) != 0;
    selected = done ? found : selected;
    current = done ? *request : current;
    chosen = chosen || done;
    return done;
}

static void put_byte(uint8_t *target, uint32_t value) {
    memcpy(target, &value, sizeof *target);
}

bool jui_host_theme(uint32_t theme, uint32_t mode, uint32_t density) {
    bool known = theme < JUI_THEME_ID_COUNT && mode < JUI_THEME_MODE_COUNT && density < JUI_THEME_DENSITY_COUNT;
    jui_theme_request request = current;
    put_byte(&request.theme, known ? theme : 0);
    put_byte(&request.mode, known ? mode : 0);
    put_byte(&request.density, known ? density : 0);
    return known && select_request(&request);
}

bool jui_host_preferences(uint32_t mode, uint32_t contrast, uint32_t motion, uint32_t text_scale) {
    bool known = mode < JUI_THEME_MODE_COUNT && contrast < JUI_THEME_CONTRAST_COUNT && motion < JUI_THEME_MOTION_COUNT;
    jui_theme_request request = current;
    put_byte(&request.mode, known ? mode : 0);
    put_byte(&request.high_contrast, contrast == JUI_THEME_CONTRAST_HIGH ? 1 : 0);
    put_byte(&request.reduced_motion, motion == JUI_THEME_MOTION_REDUCED ? 1 : 0);
    uint32_t scale = text_scale >= JUI_THEME_SCALE_PERCENT_MIN && text_scale <= UINT16_MAX ? text_scale : JUI_THEME_SCALE_PERCENT_MIN;
    memcpy(&request.text_scale_percent, &scale, sizeof request.text_scale_percent);
    return known && select_request(&request);
}

static const jui_theme_mode *mode_of(void) {
    if (!chosen && !select_request(&current)) {
        return NULL;
    }
    return &selected;
}

static uint32_t metric_of(const jui_theme_mode *mode, uint32_t slot) {
    int32_t metric = jui_theme_metric(mode, slot);
    uint32_t value = 0;
    memcpy(&value, &metric, sizeof value);
    return metric > 0 ? value : 0;
}

uint32_t jui_host_token(uint32_t token) {
    if (token >= sdk_token_count) {
        return 0;
    }
    const jui_theme_mode *mode = mode_of();
    TokenSource source = token_sources[token];
    if (source.kind == source_colour) {
        return jui_theme_colour(mode, source.slot);
    }
    uint32_t metric = metric_of(mode, source.slot);
    uint32_t line = source.kind == source_inset ? metric_of(mode, JUI_THEME_METRIC_LINE_WIDTH) : 0;
    return metric > line ? metric - line : 0;
}

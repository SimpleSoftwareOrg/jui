#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "theme/theme.h"

#include <stddef.h>
#include <string.h>

enum {
    source_metric = 0,
    source_colour = 1,
    source_inset = 2
};

typedef struct {
    uint8_t kind;
    uint8_t slot;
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
    [sdk_token_check_radius] = {source_metric, JUI_THEME_METRIC_CHECKBOX_RADIUS},
    [sdk_token_radio_size] = {source_metric, JUI_THEME_METRIC_RADIO_SIZE},
    [sdk_token_icon_size] = {source_metric, JUI_THEME_METRIC_ICON_SIZE},
    [sdk_token_card_padding] = {source_metric, JUI_THEME_METRIC_PADDING_LG},
    [sdk_token_focus_width] = {source_metric, JUI_THEME_METRIC_LINE_WIDTH_FOCUS},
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
    [sdk_token_color_focus] = {source_colour, JUI_THEME_COLOUR_FOCUS_RING},
    [sdk_token_color_selection] = {source_colour, JUI_THEME_COLOUR_PRIMARY_BG_HOVER},
    [sdk_token_color_error] = {source_colour, JUI_THEME_COLOUR_ERROR},
    [sdk_token_color_mask] = {source_colour, JUI_THEME_COLOUR_BG_MASK},
    [sdk_token_color_chart_1] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY1},
    [sdk_token_color_chart_2] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY2},
    [sdk_token_color_chart_3] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY3},
    [sdk_token_color_chart_4] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY4},
    [sdk_token_color_chart_5] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY5},
    [sdk_token_color_chart_6] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY6},
    [sdk_token_color_chart_7] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY7},
    [sdk_token_color_chart_8] = {source_colour, JUI_THEME_COLOUR_CHART_CATEGORY8},
    [sdk_token_color_sequential_low] = {source_colour, JUI_THEME_COLOUR_CHART_SEQUENTIAL_LOW},
    [sdk_token_color_sequential_high] = {source_colour, JUI_THEME_COLOUR_CHART_SEQUENTIAL_HIGH},
    [sdk_token_color_diverging_low] = {source_colour, JUI_THEME_COLOUR_CHART_DIVERGING_LOW},
    [sdk_token_color_diverging_middle] = {source_colour, JUI_THEME_COLOUR_CHART_DIVERGING_MIDDLE},
    [sdk_token_color_diverging_high] = {source_colour, JUI_THEME_COLOUR_CHART_DIVERGING_HIGH},
    [sdk_token_motion_duration] = {source_metric, JUI_THEME_METRIC_MOTION_DURATION_MID},
    [sdk_token_motion_ease_x1] = {source_metric, JUI_THEME_METRIC_MOTION_EASE_X1},
    [sdk_token_motion_ease_y1] = {source_metric, JUI_THEME_METRIC_MOTION_EASE_Y1},
    [sdk_token_motion_ease_x2] = {source_metric, JUI_THEME_METRIC_MOTION_EASE_X2},
    [sdk_token_motion_ease_y2] = {source_metric, JUI_THEME_METRIC_MOTION_EASE_Y2},
    [sdk_token_scrollbar_size] = {source_metric, JUI_THEME_METRIC_SCROLLBAR_SIZE},
    [sdk_token_scrollbar_hover_size] = {source_metric, JUI_THEME_METRIC_SCROLLBAR_HOVER_SIZE},
    [sdk_token_color_scrollbar_track] = {source_colour, JUI_THEME_COLOUR_SCROLLBAR_TRACK},
    [sdk_token_color_link] = {source_colour, JUI_THEME_COLOUR_LINK},
    [sdk_token_color_text_button] = {source_colour, JUI_THEME_COLOUR_TEXT_BUTTON},
    [sdk_token_color_popup] = {source_colour, JUI_THEME_COLOUR_BG_POPUP},
    [sdk_token_color_success_text] = {source_colour, JUI_THEME_COLOUR_SUCCESS_TEXT},
    [sdk_token_color_error_text] = {source_colour, JUI_THEME_COLOUR_ERROR_TEXT},
    [sdk_token_color_mark] = {source_colour, JUI_THEME_COLOUR_CONTROL_ITEM_BG_ACTIVE},
    [sdk_token_color_mark_sign] = {source_colour, JUI_THEME_COLOUR_MARK_SIGN},
    [sdk_token_color_mark_text] = {source_colour, JUI_THEME_COLOUR_MARK_TEXT},
    [sdk_token_mark_radius] = {source_metric, JUI_THEME_METRIC_MARK_RADIUS},
    [sdk_token_card_radius] = {source_metric, JUI_THEME_METRIC_CARD_RADIUS},
    [sdk_token_color_page_active] = {source_colour, JUI_THEME_COLOUR_PAGE_ACTIVE},
    [sdk_token_color_page_active_border] = {source_colour, JUI_THEME_COLOUR_PAGE_ACTIVE_BORDER},
    [sdk_token_color_warning_text] = {source_colour, JUI_THEME_COLOUR_WARNING_TEXT},
    [sdk_token_color_error_hover] = {source_colour, JUI_THEME_COLOUR_ERROR_HOVER},
    [sdk_token_color_error_active] = {source_colour, JUI_THEME_COLOUR_ERROR_ACTIVE},
    [sdk_token_color_text_on_error] = {source_colour, JUI_THEME_COLOUR_ERROR_ON_SOLID},
    [sdk_token_font_size_heading] = {source_metric, JUI_THEME_METRIC_TYPE_TITLE_LARGE_SIZE},
    [sdk_token_line_height_heading] = {source_metric, JUI_THEME_METRIC_TYPE_TITLE_LARGE_HEIGHT},
    [sdk_token_font_size_title] = {source_metric, JUI_THEME_METRIC_TYPE_HEADLINE_SMALL_SIZE},
    [sdk_token_line_height_title] = {source_metric, JUI_THEME_METRIC_TYPE_HEADLINE_SMALL_HEIGHT},
    [sdk_token_font_size_figure] = {source_metric, JUI_THEME_METRIC_TYPE_HEADLINE_LARGE_SIZE},
    [sdk_token_line_height_figure] = {source_metric, JUI_THEME_METRIC_TYPE_HEADLINE_LARGE_HEIGHT},
};

enum {
    phone_hit_floor = 44
};

static jui_theme_mode selected;
static bool chosen;
static bool phone;

static jui_theme_request current = {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE, 0, 0, JUI_THEME_SCALE_PERCENT_MIN};

__attribute__((noinline, minsize)) static bool select_request(const jui_theme_request *request) {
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
    uint32_t value = metric > line ? metric - line : 0;
    if (phone && token == sdk_token_card_padding) {
        return metric_of(mode, JUI_THEME_METRIC_PADDING_CONTENT_HORIZONTAL);
    }
    bool floored = phone && token == sdk_token_control_height && value < phone_hit_floor;
    return floored ? phone_hit_floor : value;
}

bool jui_host_shadow(uint32_t layer, JuiHostShadow *shadow) {
    const jui_theme_shadow *found = jui_theme_shadow_of(mode_of(), JUI_THEME_SHADOW_BOX_SHADOW);
    if (found == NULL || layer >= JUI_THEME_SHADOW_LAYER_COUNT) {
        return false;
    }
    const jui_theme_shadow_layer *part = &found->layer[layer];
    *shadow = (JuiHostShadow){part->offset_x, part->offset_y, part->blur, part->spread, part->colour};
    return true;
}

void jui_host_phone(bool on_phone) {
    phone = on_phone;
}

uint32_t jui_host_theme_id(void) {
    return current.theme;
}

uint32_t jui_host_mode(void) {
    return current.mode;
}

JuiHostTheme jui_host_theme_state(void) {
    JuiHostTheme state = {current.theme, current.mode, current.density, current.high_contrast,
                          current.reduced_motion, phone ? 1 : 0, current.text_scale_percent};
    return state;
}

static bool valid_theme(const JuiHostTheme *state) {
    bool known = state->theme < JUI_THEME_ID_COUNT && state->mode < JUI_THEME_MODE_COUNT && state->density < JUI_THEME_DENSITY_COUNT;
    return known && state->text_scale_percent >= JUI_THEME_SCALE_PERCENT_MIN;
}

bool jui_host_theme_restore(const JuiHostTheme *state) {
    if (!valid_theme(state)) {
        return false;
    }
    jui_theme_request request = {state->theme, state->mode, state->density, state->high_contrast ? 1 : 0,
                                 state->reduced_motion ? 1 : 0, state->text_scale_percent};
    bool done = select_request(&request);
    phone = done ? state->phone != 0 : phone;
    return done;
}

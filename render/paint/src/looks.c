#include "render/paint/src/internal.h"

enum {
    none = paint_none,
    keep = paint_keep,
    black = paint_black,
    text = sdk_token_color_text,
    primary = sdk_token_color_primary,
    hover = sdk_token_color_primary_hover,
    active = sdk_token_color_primary_active,
    border = sdk_token_color_border,
    background = sdk_token_color_background,
    container = sdk_token_color_container,
    fill = sdk_token_color_fill_hover,
    divider = sdk_token_color_divider,
    warning = sdk_token_color_warning_text,
    focus = sdk_token_color_focus,
    selection = sdk_token_color_selection,
    popup = sdk_token_color_popup,
    line = sdk_token_border_width,
    ring = sdk_token_focus_width,
    round = sdk_token_radius,
    card_round = sdk_token_card_radius,
    pill = sdk_token_mark_radius,
    square = sdk_token_check_radius,
    circle = sdk_token_radio_size
};

const struct paint_look paint_looks[paint_look_count] = {
    [sdk_box_surface] = {background, none, keep, keep, keep, keep, keep, line, 0},
    [sdk_box_card] = {container, divider, keep, keep, keep, keep, keep, line, card_round},
    [sdk_box_card_warning] = {container, warning, keep, keep, keep, keep, keep, line, card_round},
    [sdk_box_day] = {none, text, keep, keep, keep, keep, keep, ring, round},
    [sdk_box_day_warning] = {none, warning, keep, keep, keep, keep, keep, ring, round},
    [sdk_box_divider] = {divider, none, keep, keep, keep, keep, keep, line, 0},
    [sdk_box_button] = {container, border, keep, hover, keep, active, primary, line, round},
    [sdk_box_button_primary] = {primary, none, hover, keep, active, keep, keep, line, round},
    [sdk_box_button_borderless] = {none, none, fill, keep, fill, keep, keep, line, round},
    [sdk_box_field] = {container, border, keep, hover, keep, keep, primary, line, round},
    [sdk_box_check_off] = {container, border, keep, hover, keep, active, primary, line, square},
    [sdk_box_check_on] = {primary, primary, hover, hover, active, active, keep, line, round},
    [sdk_box_check_mark] = {primary, primary, hover, hover, active, active, keep, line, square},
    [sdk_box_check_mixed] = {primary, primary, hover, hover, active, active, keep, line, square},
    [sdk_box_radio_off] = {container, border, keep, hover, keep, active, primary, line, circle},
    [sdk_box_radio_on] = {primary, primary, hover, hover, active, active, keep, line, circle},
    [sdk_box_focus_ring] = {none, focus, keep, keep, keep, keep, keep, ring, round},
    [sdk_box_caret] = {text, none, keep, keep, keep, keep, keep, line, 0},
    [sdk_box_selection] = {selection, none, keep, keep, keep, keep, keep, line, 0},
    [sdk_box_placeholder] = {fill, none, keep, keep, keep, keep, keep, line, round},
    [sdk_box_popup] = {popup, none, keep, keep, keep, keep, keep, line, round},
    [sdk_box_mark] = {sdk_token_color_mark, none, keep, keep, keep, keep, keep, line, pill},
    [sdk_box_mark_sign] = {sdk_token_color_mark_sign, none, keep, keep, keep, keep, keep, line, pill},
    [sdk_box_page] = {sdk_token_color_page_active, sdk_token_color_page_active_border, keep, keep, keep, keep, keep, line, round},
    [sdk_box_item] = {none, none, fill, keep, fill, keep, keep, line, pill},
    [sdk_box_ink] = {black, none, keep, keep, keep, keep, keep, line, 0},
    [paint_look_ring] = {container, primary, keep, hover, keep, active, keep, line, circle},
};

const struct paint_words paint_styles[sdk_style_count] = {
    [sdk_style_body] = {text, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_caption] = {sdk_token_color_text_secondary, sdk_token_font_size_caption, sdk_token_line_height_caption, false, false},
    [sdk_style_strong] = {text, sdk_token_font_size_body, sdk_token_line_height_body, true, false},
    [sdk_style_inverse] = {sdk_token_color_text_inverse, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_placeholder] = {sdk_token_color_text_placeholder, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_link] = {sdk_token_color_link, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_error] = {sdk_token_color_error, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_borderless] = {sdk_token_color_text_button, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_code] = {text, sdk_token_font_size_body, sdk_token_line_height_body, false, true},
    [sdk_style_added] = {sdk_token_color_success_text, sdk_token_font_size_body, sdk_token_line_height_body, false, true},
    [sdk_style_removed] = {sdk_token_color_error_text, sdk_token_font_size_body, sdk_token_line_height_body, false, true},
    [sdk_style_heading] = {text, sdk_token_font_size_heading, sdk_token_line_height_heading, true, false},
    [sdk_style_note] = {sdk_token_color_error, sdk_token_font_size_caption, sdk_token_line_height_caption, false, false},
    [sdk_style_title] = {text, sdk_token_font_size_title, sdk_token_line_height_title, true, false},
    [sdk_style_chosen] = {sdk_token_color_mark_text, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_chosen_caption] = {sdk_token_color_mark_text, sdk_token_font_size_caption, sdk_token_line_height_caption, false, false},
    [sdk_style_badge] = {sdk_token_color_text_inverse, sdk_token_font_size_caption, sdk_token_line_height_caption, false, false},
    [sdk_style_page] = {sdk_token_color_mark_text, sdk_token_font_size_body, sdk_token_line_height_body, true, false},
    [sdk_style_quiet] = {sdk_token_color_text_secondary, sdk_token_font_size_body, sdk_token_line_height_body, false, false},
    [sdk_style_heading_error] = {sdk_token_color_error, sdk_token_font_size_heading, sdk_token_line_height_heading, true, false},
    [sdk_style_figure] = {text, sdk_token_font_size_figure, sdk_token_line_height_figure, true, false},
};

static const uint8_t tones[sdk_tone_count] = {
    [sdk_tone_quiet] = sdk_token_color_text_secondary,   [sdk_tone_accent] = sdk_token_color_link,
    [sdk_tone_success] = sdk_token_color_success_text,   [sdk_tone_warning] = sdk_token_color_warning_text,
    [sdk_tone_error] = sdk_token_color_error,            [sdk_tone_on_error] = sdk_token_color_text_on_error,
};

struct render_colour paint_ink(uint32_t style) {
    uint32_t tone = (style & sdk_text_tones) >> sdk_text_tone_shift;
    bool toned = tone != sdk_tone_plain && tone < sdk_tone_count;
    return paint_colour(toned ? tones[tone] : paint_words_of(style)->colour);
}

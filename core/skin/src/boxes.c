#include "skin.h"

static const BoxTokens box_tokens[sdk_box_count] = {
    [sdk_box_surface] = {sdk_token_color_container, token_none, token_none, token_none},
    [sdk_box_card] = {sdk_token_color_container, sdk_token_color_divider, sdk_token_border_width, sdk_token_radius},
    [sdk_box_divider] = {sdk_token_color_divider, token_none, token_none, token_none},
    [sdk_box_button] = {sdk_token_color_container, sdk_token_color_border, sdk_token_border_width, sdk_token_radius},
    [sdk_box_button_primary] = {sdk_token_color_primary, sdk_token_color_primary, sdk_token_border_width, sdk_token_radius},
    [sdk_box_button_borderless] = {token_none, token_none, token_none, sdk_token_radius},
    [sdk_box_field] = {sdk_token_color_container, sdk_token_color_border, sdk_token_border_width, sdk_token_radius},
    [sdk_box_check_off] = {sdk_token_color_container, sdk_token_color_border, sdk_token_border_width, sdk_token_border_width},
    [sdk_box_check_on] = {sdk_token_color_primary, sdk_token_color_primary, sdk_token_border_width, sdk_token_border_width},
    [sdk_box_focus_ring] = {token_none, sdk_token_color_focus, sdk_token_focus_width, sdk_token_radius},
    [sdk_box_caret] = {sdk_token_color_text, token_none, token_none, token_none},
    [sdk_box_selection] = {sdk_token_color_selection, token_none, token_none, token_none},
    [sdk_box_placeholder] = {sdk_token_color_fill_hover, sdk_token_color_border, sdk_token_border_width, token_none},
};

static uint32_t accent_of(uint32_t variants) {
    if ((variants & sdk_variant_pressed) != 0) {
        return sdk_token_color_primary_active;
    }
    return (variants & (sdk_variant_hover | sdk_variant_focused)) != 0 ? sdk_token_color_primary_hover : token_none;
}

static BoxTokens with_variants(BoxTokens tokens, uint32_t box, uint32_t variants) {
    uint32_t accent = accent_of(variants);
    if (accent == token_none) {
        return tokens;
    }
    if (box == sdk_box_button_primary) {
        tokens.fill = accent;
    }
    if (box == sdk_box_button_primary || box == sdk_box_button || box == sdk_box_field || box == sdk_box_check_off) {
        tokens.border = accent;
    }
    if (box == sdk_box_button_borderless) {
        tokens.fill = sdk_token_color_fill_hover;
    }
    return tokens;
}

BoxTokens skin_box_tokens(uint32_t box, uint32_t variants) {
    BoxTokens none = {token_none, token_none, token_none, token_none};
    return box < sdk_box_count ? with_variants(box_tokens[box], box, variants) : none;
}

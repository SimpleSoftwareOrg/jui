#include "parts.h"

static const uint32_t mark_thickness = 1;
static const uint32_t mark_dashes = 3;
static const uint32_t mark_dash = 2;

static bool marked(SdkNode node, uint32_t slot, uint32_t index) {
    return index < sdk_list_count(node, slot) && sdk_list_value(node, slot, index) != 0;
}

bool chart_unknown(SdkNode node, uint32_t index) {
    uint32_t kind = sdk_kind(node);
    if (kind == chart_pie_chart) {
        return marked(node, chart_pie_chart_unknown, index) && index < sdk_list_count(node, chart_pie_chart_values);
    }
    bool scattered = kind != chart_series || sdk_list_count(node, chart_series_x) > 0;
    return !scattered && marked(node, chart_series_unknown, index) && chart_has_value(node, index);
}

int64_t chart_known(SdkNode node, uint32_t slot, uint32_t index) {
    return chart_unknown(node, index) ? 0 : sdk_list_wide(node, slot, index);
}

static uint32_t plain_words(const char *words) {
    sdk_scratch_clear();
    for (uint32_t index = 0; words[index] != 0; index++) {
        (void)sdk_scratch_put((uint32_t)words[index]);
    }
    return sdk_ref_scratch;
}

uint32_t chart_unknown_slot(SdkNode node) {
    uint32_t slot = sdk_kind(node) == chart_pie_chart ? chart_pie_chart_unknown_label : chart_series_unknown_label;
    return sdk_text_length(node, slot) > 0 ? slot : sdk_slot_count;
}

uint32_t chart_unknown_words(SdkNode node) {
    uint32_t slot = chart_unknown_slot(node);
    return slot < sdk_slot_count ? slot : plain_words(chart_unknown_plain);
}

uint32_t chart_unknown_rest(void) {
    return plain_words("+ ?");
}

uint32_t chart_unknown_parts(SdkNode node) {
    uint32_t count = chart_less(sdk_list_count(node, chart_pie_chart_unknown), chart_mark_cap);
    uint32_t unknown = 0;
    for (uint32_t index = 0; index < count; index++) {
        unknown += chart_unknown(node, index) ? 1 : 0;
    }
    return unknown;
}

uint32_t chart_unknown_count(SdkNode node, uint32_t index) {
    uint32_t count = 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        count += chart_unknown(sdk_child(node, series), index) ? 1 : 0;
    }
    return count;
}

static uint32_t unknown_in(SdkNode node, uint32_t slot) {
    uint32_t count = chart_less(sdk_list_count(node, slot), chart_mark_cap);
    uint32_t unknown = 0;
    while (unknown < count && chart_unknown(node, unknown)) {
        unknown++;
    }
    return unknown == count ? count : 0;
}

bool chart_nothing_known(SdkNode node) {
    if (sdk_kind(node) == chart_pie_chart) {
        return unknown_in(node, chart_pie_chart_values) > 0;
    }
    uint32_t unknown = 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        SdkNode child = sdk_child(node, series);
        uint32_t places = unknown_in(child, chart_series_values);
        if (places < sdk_list_count(child, chart_series_values)) {
            return false;
        }
        unknown += places;
    }
    return unknown > 0;
}

void chart_unknown_middle(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t words = chart_unknown_words(node);
    SdkSize text = sdk_text_size(node, words, sdk_style_caption, sdk_pack_mask);
    uint32_t left = sdk_left(point) + (sdk_width(size) - chart_less(sdk_width(text), sdk_width(size))) / chart_halves;
    uint32_t top = sdk_top(point) + (sdk_height(size) - chart_less(sdk_height(text), sdk_height(size))) / chart_halves;
    sdk_text_draw_width(node, words, sdk_point(left, top), sdk_style_caption | sdk_text_one_line | sdk_width(size) << sdk_text_width_shift);
}

void chart_axis_known(SdkNode node, const ChartPlot *plot) {
    if (chart_nothing_known(node)) {
        chart_unknown_middle(sdk_child(node, 0), sdk_point(plot->left, plot->top), sdk_size(plot->width, plot->height));
    } else {
        chart_value_axis(plot);
    }
}

static void dashes(uint32_t centre, uint32_t foot) {
    uint32_t dash = mark_dash * chart_quarter;
    uint32_t colour = sdk_token(sdk_token_color_text_secondary);
    for (uint32_t index = 0; index < mark_dashes; index++) {
        uint32_t under = foot - chart_less(dash * (index * chart_halves + 1), foot);
        chart_block(sdk_point(centre, under - chart_less(dash, under)), sdk_point(centre + mark_thickness * chart_quarter, under), colour);
    }
}

static bool sign_fits(SdkNode node, const char *word, SdkPoint sides, uint32_t foot) {
    uint32_t left = sdk_left(sides);
    uint32_t right = sdk_top(sides);
    uint32_t sign = plain_words(word);
    SdkSize text = sdk_text_size(node, sign, sdk_style_caption, sdk_pack_mask);
    uint32_t centre = (left + right) / chart_halves;
    if (sdk_width(text) * chart_quarter > right - left) {
        return false;
    }
    uint32_t bottom = foot / chart_quarter;
    SdkPoint corner = sdk_point(centre / chart_quarter - sdk_width(text) / chart_halves, bottom - chart_less(sdk_height(text), bottom));
    sdk_text_draw_width(node, sign, corner, sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
    return true;
}

void chart_unknown_mark(SdkNode node, uint32_t left, uint32_t right, uint32_t foot) {
    if (!sign_fits(node, "?", sdk_point(left, right), foot)) {
        dashes((left + right) / chart_halves, foot);
    }
}

void chart_unknown_spot(SdkNode node, SdkPoint centre, uint32_t room) {
    uint32_t sign = plain_words("?");
    SdkSize text = sdk_text_size(node, sign, sdk_style_caption, sdk_pack_mask);
    uint32_t across = sdk_left(centre) / chart_quarter;
    uint32_t down = sdk_top(centre) / chart_quarter;
    if (chart_more(sdk_width(text), sdk_height(text) / chart_halves) <= room) {
        SdkPoint corner = sdk_point(across - chart_less(sdk_width(text) / chart_halves, across), down - chart_less(sdk_height(text) / chart_halves, down));
        sdk_text_draw_width(node, sign, corner, sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
    }
}

void chart_zero_mark(SdkNode node, uint32_t left, uint32_t right, uint32_t foot) {
    if (!sign_fits(node, "0", sdk_point(left, right), foot)) {
        uint32_t aside = (right - left) / chart_quarter;
        uint32_t top = foot - chart_less(mark_dash * chart_quarter, foot);
        chart_block(sdk_point(left + aside, top), sdk_point(right - aside, foot), sdk_token(sdk_token_color_text_secondary));
    }
}

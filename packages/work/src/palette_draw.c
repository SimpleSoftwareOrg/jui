#include "palette.h"

#include "catalog.h"
#include "packages/shared/shared.h"

typedef struct {
    SdkPoint point;
    SdkSize size;
    bool narrow;
    bool hovered;
} RowBox;

typedef struct {
    bool starts_group;
    bool has_note;
    bool has_keys;
} RowSpoken;

static const uint8_t sign_icons[shared_sign_count] = {0, 19, 52, 13, 58, 14, 8, 21, 33, 42, 18, 61};
static const uint8_t word_results[] = " results";

uint32_t palette_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / palette_halves : 0;
}

static uint32_t speak_part(SdkNode node, uint32_t raw, const char *field, uint32_t used) {
    uint32_t next = used > 0 && used + palette_halves < palette_kept_bytes ? used + palette_halves : used;
    if (next > used) {
        palette_bytes()[used] = ',';
        palette_bytes()[used + 1] = ' ';
    }
    uint32_t length = palette_copy(node, shared_row_field(node, work_palette_rows, raw, field), next, palette_kept_bytes);
    return length > 0 ? next + length : used;
}

static void speak_row(SdkNode node, uint32_t raw, const RowSpoken *spoken, uint32_t entry) {
    uint32_t used = spoken->starts_group ? speak_part(node, raw, "group", 0) : 0;
    used = speak_part(node, raw, "label", used);
    used = spoken->has_note ? speak_part(node, raw, "note", used) : used;
    used = spoken->has_keys ? speak_part(node, raw, "keys", used) : used;
    palette_put(used);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
}

static void expose_row(SdkNode node, const PaletteItem *item, const RowBox *box, const RowSpoken *spoken) {
    uint32_t entry = sdk_a11y_row(node, palette_list_row, item->ordinal + 1, sdk_role_option);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, box->point, box->size);
    speak_row(node, item->raw, spoken, entry);
    sdk_a11y_row_position(entry, sdk_axis_vertical, item->ordinal + 1, sdk_word(node, pal_word_valid_count));
    uint32_t flags = sdk_a11y_has_selected | (palette_is_chosen(node, item->raw) ? sdk_a11y_selected | sdk_a11y_active : 0);
    sdk_a11y_row_state(entry, flags);
}

static uint32_t paint_keys(SdkNode node, uint32_t raw, const RowBox *box) {
    if (box->narrow) {
        return 0;
    }
    uint32_t slot = shared_row_field(node, work_palette_rows, raw, "keys");
    uint32_t style = sdk_style_caption | sdk_text_one_line;
    uint32_t width = sdk_width(sdk_text_size(node, slot, style, 0));
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t gap = sdk_token(sdk_token_gap);
    if (width == 0 || sdk_width(box->size) <= pad * palette_halves + width + gap) {
        return 0;
    }
    uint32_t left = sdk_left(box->point) + sdk_width(box->size) - pad - width;
    uint32_t top = sdk_top(box->point) + palette_centered(sdk_height(box->size), sdk_token(sdk_token_line_height_caption));
    sdk_text_draw_width(node, slot, sdk_point(left, top), style | width << sdk_text_width_shift);
    return width + gap;
}

static uint32_t paint_sign(SdkNode node, uint32_t raw, SdkPoint point, uint32_t height) {
    uint32_t sign = shared_row_sign(node, work_palette_rows, raw);
    if (sign == shared_sign_none || sign >= shared_sign_count) {
        return 0;
    }
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    sdk_icon(sdk_point(sdk_left(point) + pad, sdk_top(point) + palette_centered(height, icon)), sdk_size(icon, icon), sign_icons[sign], sdk_style_caption);
    return icon + sdk_token(sdk_token_gap);
}

static bool paint_note(SdkNode node, uint32_t raw, SdkPoint point, SdkSize room) {
    uint32_t gap = sdk_token(sdk_token_gap);
    if (sdk_width(room) <= gap) {
        return false;
    }
    uint32_t avail = sdk_width(room) - gap;
    uint32_t slot = shared_row_field(node, work_palette_rows, raw, "note");
    uint32_t style = sdk_style_caption | sdk_text_one_line;
    uint32_t note_w = sdk_width(sdk_text_size(node, slot, style, 0));
    uint32_t min_w = sdk_token(sdk_token_line_height_caption) * palette_thirds;
    if (note_w == 0 || (note_w > avail && avail < min_w)) {
        return false;
    }
    uint32_t draw_w = palette_less(note_w, avail);
    uint32_t top = sdk_top(point) + palette_centered(sdk_height(room), sdk_token(sdk_token_line_height_caption));
    sdk_text_draw_width(node, slot, sdk_point(sdk_left(point) + gap, top), style | draw_w << sdk_text_width_shift);
    return true;
}

static void paint_ground(const RowBox *box, bool chosen) {
    if (chosen) {
        sdk_rect(box->point, box->size, sdk_box_selection);
        sdk_rect(box->point, box->size, sdk_box_focus_ring);
    } else if (box->hovered) {
        sdk_rect(box->point, box->size, sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
}

static bool paint_words(SdkNode node, uint32_t raw, SdkPoint point, SdkSize room) {
    uint32_t style = sdk_style_body | sdk_text_one_line;
    uint32_t label = shared_row_field(node, work_palette_rows, raw, "label");
    uint32_t label_w = sdk_width(sdk_text_size(node, label, style, 0));
    uint32_t avail = sdk_width(room);
    uint32_t top = sdk_top(point) + palette_centered(sdk_height(room), sdk_token(sdk_token_line_height_body));
    sdk_text_draw_width(node, label, sdk_point(sdk_left(point), top), style | palette_less(label_w, avail) << sdk_text_width_shift);
    SdkPoint after = sdk_point(sdk_left(point) + label_w, sdk_top(point));
    return label_w <= avail && paint_note(node, raw, after, sdk_size(avail - label_w, sdk_height(room)));
}

static void paint_row(SdkNode node, const PaletteItem *item, const RowBox *box) {
    paint_ground(box, palette_is_chosen(node, item->raw));
    uint32_t lead = paint_sign(node, item->raw, box->point, sdk_height(box->size));
    uint32_t tail = paint_keys(node, item->raw, box);
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t taken = pad * palette_halves + lead + tail;
    uint32_t avail = palette_more(sdk_width(box->size), taken) - taken;
    SdkPoint point = sdk_point(sdk_left(box->point) + pad + lead, sdk_top(box->point));
    bool has_note = paint_words(node, item->raw, point, sdk_size(avail, sdk_height(box->size)));
    RowSpoken spoken = {item->starts_group, has_note, tail > 0};
    expose_row(node, item, box, &spoken);
}

static void paint_heading(SdkNode node, uint32_t raw, SdkPoint point, SdkSize size) {
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t inner = sdk_width(size) > pad * palette_halves ? sdk_width(size) - pad * palette_halves : 0;
    uint32_t slot = shared_row_field(node, work_palette_rows, raw, "group");
    uint32_t top = sdk_top(point) + palette_centered(sdk_height(size), sdk_token(sdk_token_line_height_caption));
    sdk_text_draw_width(node, slot, sdk_point(sdk_left(point) + pad, top), sdk_style_caption | sdk_text_one_line | inner << sdk_text_width_shift);
}

static void paint_item(const PaletteDrawCtx *ctx, const PaletteItem *item, SdkPoint row_pt, uint32_t tall) {
    SdkSize row_sz = sdk_size(sdk_width(ctx->layout->size), tall);
    if (item->is_heading) {
        paint_heading(ctx->node, item->raw, row_pt, row_sz);
        return;
    }
    bool over = ctx->has_hover && !ctx->hovered->is_heading && ctx->hovered->raw == item->raw;
    RowBox box = {row_pt, row_sz, ctx->layout->narrow, over};
    paint_row(ctx->node, item, &box);
}

static void expose_list(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t list = sdk_a11y_row(node, palette_list_row, 0, sdk_role_listbox);
    if (list != sdk_node_none) {
        sdk_a11y_row_box(list, point, size);
        sdk_a11y_row_text(list, work_palette_label);
    }
}

static void paint_lines(const PaletteDrawCtx *ctx, SdkPoint point, uint32_t start, uint32_t shown) {
    uint32_t top = sdk_top(point);
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(ctx->node, &iter);
    while (palette_iter_next(ctx->node, &iter, &item) && item.line < start + shown) {
        if (item.line >= start) {
            uint32_t tall = item.is_heading ? ctx->layout->heading_h : ctx->layout->row_h;
            paint_item(ctx, &item, sdk_point(sdk_left(point), top), tall);
            top += tall;
        }
    }
}

static void paint_rows(const PaletteDrawCtx *ctx) {
    const PaletteLayout *layout = ctx->layout;
    SdkPoint point = sdk_point(sdk_left(layout->box), sdk_top(layout->box) + layout->field_h + layout->div_h);
    SdkSize size = sdk_size(sdk_width(layout->size), layout->body_h);
    uint32_t start = sdk_word(ctx->node, pal_word_scroll);
    uint32_t shown = sdk_width(palette_span(ctx->node, layout, start, layout->body_h));
    expose_list(ctx->node, point, size);
    paint_lines(ctx, point, start, shown);
    SdkRows rows = {start, shown, sdk_word(ctx->node, pal_word_line_count)};
    sdk_scroll_rows(ctx->node, point, size, &rows);
}

static void paint_empty(SdkNode node, const PaletteLayout *layout) {
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t inner = sdk_width(layout->size) > pad * palette_halves ? sdk_width(layout->size) - pad * palette_halves : 0;
    uint32_t top = sdk_top(layout->box) + layout->field_h + layout->div_h + pad;
    sdk_text_draw_width(node, work_palette_empty_text, sdk_point(sdk_left(layout->box) + pad, top), sdk_style_caption | inner << sdk_text_width_shift);
}

void palette_paint_body(const PaletteDrawCtx *ctx) {
    if (ctx->layout->body_h == 0) {
        return;
    }
    if (sdk_word(ctx->node, pal_word_valid_count) > 0) {
        paint_rows(ctx);
        return;
    }
    paint_empty(ctx->node, ctx->layout);
}

static void put_number(uint32_t value) {
    uint32_t scale = 1;
    while (value / scale >= palette_decimal) {
        scale *= palette_decimal;
    }
    for (; scale > 0; scale /= palette_decimal) {
        (void)sdk_scratch_put('0' + value / scale % palette_decimal);
    }
}

static uint32_t spoken_count(SdkNode node, uint32_t count) {
    if (palette_flag(node, pal_flag_waiting) && palette_flag(node, pal_flag_spoke)) {
        return sdk_word(node, pal_word_spoke_count);
    }
    (void)sdk_set_word(node, pal_word_spoke_count, count);
    palette_set_flag(node, pal_flag_spoke, true);
    return count;
}

static void put_count(uint32_t count) {
    sdk_scratch_clear();
    put_number(count);
    uint32_t length = sizeof word_results - 1 - (count == 1 ? 1 : 0);
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(word_results[i]);
    }
}

static void expose_status(SdkNode node, const PaletteLayout *layout) {
    uint32_t count = sdk_word(node, pal_word_valid_count);
    if (count == 0 && sdk_text_length(node, work_palette_query) == 0) {
        return;
    }
    uint32_t spoke = spoken_count(node, count);
    uint32_t entry = sdk_a11y_row(node, palette_count_row, 0, sdk_role_status);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, layout->box, 0);
    put_count(spoke);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    sdk_a11y_row_state(entry, sdk_a11y_live_polite);
}

void palette_expose_all(SdkNode node, const PaletteLayout *layout) {
    sdk_a11y(node, sdk_role_combobox, work_palette_label);
    sdk_a11y_state(node, sdk_a11y_has_expanded | sdk_a11y_expanded, work_palette_query);
    if (sdk_text_length(node, work_palette_query) == 0 && sdk_text_length(node, work_palette_placeholder) > 0) {
        sdk_a11y_description(node, work_palette_placeholder);
    } else if (sdk_word(node, pal_word_valid_count) == 0 && sdk_text_length(node, work_palette_query) > 0) {
        sdk_a11y_description(node, work_palette_empty_text);
    }
    expose_status(node, layout);
}

void palette_update_hover(SdkNode node, const PaletteLayout *layout, bool *has_hover, PaletteItem *hovered) {
    SdkPoint where = sdk_hover_point(node);
    *has_hover = false;
    if (where == sdk_hover_none) {
        return;
    }
    if (sdk_top(where) < layout->field_h) {
        sdk_hover_takes(node, sdk_hover_text);
        return;
    }
    *has_hover = palette_hit(node, layout, where, hovered) && !hovered->is_heading;
    sdk_hover_takes(node, *has_hover ? 1 : 0);
}

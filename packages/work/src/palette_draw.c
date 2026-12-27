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
static const char word_result[] = " result";
static const char word_results[] = " results";

uint32_t palette_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / palette_halves : 0;
}

typedef struct {
    uint8_t buf[palette_name_cap];
    uint32_t used;
    uint32_t raw;
} NameBuf;

static void add_part(SdkNode node, NameBuf *out, const char *field, uint32_t max_part) {
    uint32_t slot = shared_row_field(node, work_palette_rows, out->raw, field);
    uint32_t next = out->used;
    if (next > 0 && next + palette_halves <= palette_name_cap) {
        out->buf[next++] = ',';
        out->buf[next++] = ' ';
    }
    uint32_t cap = palette_less(palette_name_cap, next + max_part);
    uint32_t left = cap > next ? cap - next : 0;
    SdkTextSpan span = {out->buf + next, left, 0};
    uint32_t len = left > 0 ? palette_less(sdk_text_copy(node, slot, &span), left) : 0;
    if (len > 0) {
        out->used = next + len;
    }
}

static void speak_row(SdkNode node, uint32_t raw, const RowSpoken *spoken, uint32_t entry) {
    NameBuf out = {{0}, 0, raw};
    if (spoken->starts_group) {
        add_part(node, &out, "group", palette_group_max);
    }
    add_part(node, &out, "label", palette_name_cap);
    if (spoken->has_note) {
        add_part(node, &out, "note", palette_group_max);
    }
    if (spoken->has_keys) {
        add_part(node, &out, "keys", palette_group_max);
    }
    sdk_scratch_clear();
    for (uint32_t i = 0; i < out.used && sdk_scratch_put(out.buf[i]) != 0; i++) {
    }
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

static void paint_row(SdkNode node, const PaletteItem *item, const RowBox *box) {
    if (palette_is_chosen(node, item->raw)) {
        sdk_rect(box->point, box->size, sdk_box_selection);
        sdk_rect(box->point, box->size, sdk_box_focus_ring);
    } else if (box->hovered) {
        sdk_rect(box->point, box->size, sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
    uint32_t lead = paint_sign(node, item->raw, box->point, sdk_height(box->size));
    uint32_t tail = paint_keys(node, item->raw, box);
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t taken = pad * palette_halves + lead + tail;
    uint32_t avail = sdk_width(box->size) > taken ? sdk_width(box->size) - taken : 0;
    uint32_t label = shared_row_field(node, work_palette_rows, item->raw, "label");
    uint32_t label_w = sdk_width(sdk_text_size(node, label, sdk_style_body | sdk_text_one_line, 0));
    uint32_t draw_w = palette_less(label_w, avail);
    uint32_t text_top = sdk_top(box->point) + palette_centered(sdk_height(box->size), sdk_token(sdk_token_line_height_body));
    SdkPoint text_pt = sdk_point(sdk_left(box->point) + pad + lead, text_top);
    sdk_text_draw_width(node, label, text_pt, sdk_style_body | sdk_text_one_line | draw_w << sdk_text_width_shift);
    bool has_note = label_w <= avail && paint_note(node, item->raw, sdk_point(sdk_left(text_pt) + label_w, sdk_top(box->point)), sdk_size(avail - label_w, sdk_height(box->size)));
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

static void paint_rows(const PaletteDrawCtx *ctx) {
    const PaletteLayout *layout = ctx->layout;
    SdkPoint body_pt = sdk_point(sdk_left(layout->box), sdk_top(layout->box) + layout->field_h + layout->div_h);
    SdkSize body_sz = sdk_size(sdk_width(layout->size), layout->body_h);
    uint32_t list = sdk_a11y_row(ctx->node, palette_list_row, 0, sdk_role_listbox);
    if (list != sdk_node_none) {
        sdk_a11y_row_box(list, body_pt, body_sz);
        sdk_a11y_row_text(list, work_palette_label);
    }
    uint32_t start = sdk_word(ctx->node, pal_word_scroll);
    uint32_t top = sdk_top(body_pt);
    uint32_t drawn = 0;
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(ctx->node, &iter);
    while (palette_iter_next(ctx->node, &iter, &item) && drawn < palette_max_drawn) {
        uint32_t tall = item.is_heading ? layout->heading_h : layout->row_h;
        if (item.line >= start && top + tall > sdk_top(body_pt) + layout->body_h) {
            break;
        }
        if (item.line >= start) {
            paint_item(ctx, &item, sdk_point(sdk_left(body_pt), top), tall);
            drawn += item.is_heading ? 0 : 1;
            top += tall;
        }
    }
    SdkRows rows = {start, sdk_width(palette_span(ctx->node, layout, start, layout->body_h)), sdk_word(ctx->node, pal_word_line_count)};
    sdk_scroll_rows(ctx->node, body_pt, body_sz, &rows);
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

static void expose_status(SdkNode node, const PaletteLayout *layout) {
    uint32_t count = sdk_word(node, pal_word_valid_count);
    if (count == 0 && sdk_text_length(node, work_palette_query) == 0) {
        return;
    }
    bool waiting = palette_flag(node, pal_flag_waiting);
    uint32_t spoke = palette_flag(node, pal_flag_spoke) ? sdk_word(node, pal_word_spoke_count) : count;
    if (!waiting) {
        spoke = count;
        (void)sdk_set_word(node, pal_word_spoke_count, count);
        palette_set_flag(node, pal_flag_spoke, true);
    }
    uint32_t entry = sdk_a11y_row(node, palette_count_row, 0, sdk_role_status);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, layout->box, 0);
    sdk_scratch_clear();
    put_number(spoke);
    const char *tail = spoke == 1 ? word_result : word_results;
    for (uint32_t i = 0; tail[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)tail[i]);
    }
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

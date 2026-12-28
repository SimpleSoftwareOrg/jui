#include "parts.h"

enum { box_edge = 2 };

typedef struct {
    uint32_t tone;
    uint32_t width;
    bool filled;
    bool past;
    bool today;
    bool chosen;
    bool open;
} DayBox;

static uint32_t either(bool first, uint32_t yes, uint32_t otherwise) { return first ? yes : otherwise; }

static DayBox box_of(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t worst = form_entry_day_worst(node, cell->serial, 0, 0);
    bool past = cell->serial < metrics->today;
    uint32_t across = metrics->column > form_box_gap ? metrics->column - form_box_gap : metrics->column;
    return (DayBox){
        .tone = either(!past && worst >= sdk_tone_warning, worst, 0),
        .width = form_less((uint32_t)metrics->day_height - form_box_gap, across),
        .filled = worst != sdk_tone_plain,
        .past = past,
        .today = cell->serial == metrics->today,
        .chosen = cell->serial == metrics->chosen,
        .open = form_allowed(marks, cell->serial),
    };
}

static uint32_t number_style(const DayBox *box, bool caption) {
    if (!box->filled && box->today) {
        return either(caption, sdk_style_chosen_caption, sdk_style_chosen);
    }
    if (box->chosen && box->filled) {
        return sdk_style_inverse;
    }
    if (!box->chosen && !box->open) {
        return sdk_style_placeholder;
    }
    if (box->filled && !box->past) {
        return either(caption, sdk_style_caption | sdk_text_strong, sdk_style_strong) | box->tone << sdk_text_tone_shift;
    }
    return either(caption, sdk_style_caption, sdk_style_body);
}

static bool number_fits(SdkNode node, uint32_t style, uint32_t width) {
    uint32_t edge = (sdk_token(sdk_token_focus_width) + box_edge) * form_halves;
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0)) + edge <= width;
}

static uint32_t fitted_style(SdkNode node, DayBox *box, uint32_t column) {
    uint32_t style = number_style(box, false);
    if ((!box->filled && !box->chosen) || number_fits(node, style, box->width)) {
        return style;
    }
    style = number_style(box, true);
    if (!number_fits(node, style, box->width)) {
        box->width = column > box_edge ? column - box_edge : column;
    }
    return style;
}

static uint32_t frame_of(const DayBox *box) {
    uint32_t frame = either(box->tone == sdk_tone_warning, sdk_box_day_warning, sdk_box_day);
    frame |= either(box->tone == sdk_tone_error, (uint32_t)sdk_variant_error << sdk_variant_shift, 0);
    return frame | either(!box->open && !box->chosen, (uint32_t)sdk_variant_disabled << sdk_variant_shift, 0);
}

static void paint_chosen(const DayBox *box, SdkPoint point, SdkSize size, bool pointed) {
    if (!box->filled) {
        form_paint_outline(point, size, sdk_box_button_primary);
        return;
    }
    sdk_rect(point, size, sdk_box_button_primary | either(pointed, (uint32_t)sdk_variant_hover << sdk_variant_shift, 0));
    if (box->tone != 0) {
        sdk_rect(point, size, frame_of(box));
    }
}

uint32_t form_day_box(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    DayBox box = box_of(node, cell, marks, metrics);
    uint32_t style = fitted_style(node, &box, metrics->column);
    bool pointed = box.open && cell->serial == marks->pointed;
    SdkPoint point = sdk_point(sdk_left(cell->point) + form_centered(metrics->column, box.width), sdk_top(cell->point));
    SdkSize size = sdk_size(box.width, (uint32_t)metrics->day_height - form_box_gap);
    if (pointed && !box.chosen) {
        sdk_rect(cell->point, sdk_size(metrics->column, metrics->day_height), sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
    if (box.chosen) {
        paint_chosen(&box, point, size, pointed);
    } else if (box.filled) {
        sdk_rect(point, size, either(box.past, sdk_box_placeholder, frame_of(&box)));
    }
    return style;
}

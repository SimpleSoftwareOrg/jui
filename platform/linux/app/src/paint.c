#include <stdio.h>
#include <string.h>

#include "app.h"

enum { pixel = 64, card_margin = 24, card_padding = 20, field_height = 36, button_height = 34, button_width = 132 };

static const struct render_colour page = {245, 245, 245, 255};
static const struct render_colour white = {255, 255, 255, 255};
static const struct render_colour line = {217, 217, 217, 255};
static const struct render_colour ink = {0, 0, 0, 224};
static const struct render_colour quiet = {0, 0, 0, 166};
static const struct render_colour primary = {22, 119, 255, 255};
static const struct render_colour primary_hover = {64, 150, 255, 255};
static const struct render_colour hover = {0, 0, 0, 15};
static const struct render_colour danger = {232, 17, 35, 255};
static const struct render_colour shadow = {0, 0, 0, 30};
static const struct render_colour clear = {0, 0, 0, 0};

int32_t app_pixels(const struct app_state *app, int32_t logical) {
    return (int32_t)((int64_t)logical * app->size.scale * pixel / 120);
}

static struct render_area area_of(const struct app_state *app, int32_t left, int32_t top, int32_t width, int32_t height) {
    struct render_area area = {app_pixels(app, left), app_pixels(app, top), app_pixels(app, width), app_pixels(app, height)};
    return area;
}

static void box(struct app_state *app, struct app_hit place, int32_t radius, struct render_colour fill, struct render_colour border) {
    int32_t corner = app_pixels(app, radius);
    struct render_box_style style = {{corner, corner, corner, corner}, border.alpha == 0 ? 0 : app_pixels(app, 1), fill, border};
    struct render_area area = area_of(app, place.left, place.top, place.width, place.height);
    render_list_box(&app->list, &area, &style);
}

static void add_hit(struct app_state *app, uint32_t kind, struct app_hit place) {
    if (app->hit_count < app_hit_capacity) {
        place.kind = kind;
        app->hits[app->hit_count++] = place;
    }
}

static int32_t text_at(struct app_state *app, const struct text_font *font, int32_t size, struct render_colour colour, int32_t left, int32_t top,
                       const char *text, uint32_t length) {
    struct text_style style = {font, app_pixels(app, size), colour};
    struct text_span span = {(const uint8_t *)text, length};
    struct text_canvas canvas = {&app->list, &app->atlas};
    struct text_pen pen = {app_pixels(app, left), app_pixels(app, top) + text_ascent(&style)};
    app->missing += text_draw(&canvas, &style, span, pen);
    return text_width(&style, span);
}

static void title_bar(struct app_state *app) {
    int32_t width = app->size.width;
    struct app_hit bar = {0, 0, 0, width, app_title_height};
    box(app, bar, 0, white, clear);
    struct app_hit divider = {0, 0, app_title_height - 1, width, 1};
    box(app, divider, 0, line, clear);
    add_hit(app, hit_title, bar);
    const char title[] = "JUI \xE2\x80\x94 Linux";
    text_at(app, &app->fonts.strong, 14, ink, 14, 9, title, sizeof title - 1);
    const char *const marks[] = {"\xE2\x80\x93", "", "\xC3\x97"};
    const uint32_t kinds[] = {hit_minimize, hit_maximize, hit_close};
    for (int32_t index = 0; index < 3; index++) {
        struct app_hit button = {0, width - (3 - index) * app_button_width, 0, app_button_width, app_title_height - 1};
        bool lit = app->hovered == kinds[index];
        box(app, button, 0, lit ? (kinds[index] == hit_close ? danger : hover) : clear, clear);
        add_hit(app, kinds[index], button);
        if (kinds[index] == hit_maximize) {
            struct app_hit frame = {0, button.left + 18, 13, 10, 10};
            box(app, frame, 1, clear, ink);
        } else {
            text_at(app, &app->fonts.regular, 16, lit && kinds[index] == hit_close ? white : ink, button.left + 17, 7, marks[index], (uint32_t)strlen(marks[index]));
        }
    }
}

static void paragraph(struct app_state *app, int32_t left, int32_t *top, int32_t width, const char *text) {
    struct text_style style = {&app->fonts.regular, app_pixels(app, 14), quiet};
    struct text_span span = {(const uint8_t *)text, (uint32_t)strlen(text)};
    struct text_line lines[8];
    struct text_lines wrapped = {lines, 8, 0};
    text_wrap(&style, span, app_pixels(app, width), &wrapped);
    for (uint32_t index = 0; index < wrapped.count; index++) {
        text_at(app, &app->fonts.regular, 14, quiet, left, *top, text + lines[index].start, lines[index].end - lines[index].start);
        *top += 22;
    }
}

static void field(struct app_state *app, int32_t left, int32_t top, int32_t width) {
    struct app_hit place = {0, left, top, width, field_height};
    box(app, place, 6, white, app->field_focused ? primary : line);
    add_hit(app, hit_field, place);
    int32_t typed = text_at(app, &app->fonts.regular, 14, ink, left + 11, top + 8, app->field, app->field_length);
    struct text_style style = {&app->fonts.regular, app_pixels(app, 14), ink};
    struct text_span span = {(const uint8_t *)app->field, app->field_length};
    int32_t caret = text_caret(&style, span, app->caret);
    int32_t after = app_pixels(app, left + 11);
    if (app->preedit_length > 0) {
        struct text_pen pen = {after + caret, app_pixels(app, top + 8) + text_ascent(&style)};
        struct text_canvas canvas = {&app->list, &app->atlas};
        struct text_span pending = {(const uint8_t *)app->preedit, app->preedit_length};
        app->missing += text_draw(&canvas, &style, pending, pen);
        caret += text_width(&style, pending);
    }
    if (app->field_focused) {
        struct render_area bar = {after + caret, app_pixels(app, top + 8), app_pixels(app, 1) > pixel ? app_pixels(app, 1) : pixel, app_pixels(app, 20)};
        struct render_box_style style_bar = {{0, 0, 0, 0}, 0, ink, ink};
        render_list_box(&app->list, &bar, &style_bar);
        wayland_text_area(app->window, left + 11 + caret / pixel * 120 / (int32_t)app->size.scale, top + 8, 20);
    }
    (void)typed;
}

static void button(struct app_state *app, int32_t left, int32_t top) {
    struct app_hit place = {0, left, top, button_width, button_height};
    bool lit = app->hovered == hit_button;
    box(app, place, 6, lit ? primary_hover : primary, clear);
    add_hit(app, hit_button, place);
    const char label[] = "\xD0\x9D\xD0\xB0\xD1\x82\xD0\xB8\xD1\x81\xD0\xBD\xD0\xB8";
    text_at(app, &app->fonts.strong, 14, white, left + 22, top + 7, label, sizeof label - 1);
}

static void card(struct app_state *app) {
    int32_t left = card_margin;
    int32_t top = app_title_height + card_margin;
    int32_t width = app->size.width - card_margin * 2;
    struct app_hit place = {0, left, top, width, 380};
    struct render_area area = area_of(app, left, top + 2, width, 380);
    struct render_shadow_style soft = {app_pixels(app, 8), app_pixels(app, 8), shadow};
    render_list_shadow(&app->list, &area, &soft);
    box(app, place, 8, white, line);
    int32_t inner = left + card_padding;
    int32_t cursor = top + card_padding;
    const char heading[] = "\xD0\x97\xD0\xB4\xD1\x80\xD0\xB0\xD0\xB2\xD0\xB5\xD0\xB9, JUI";
    text_at(app, &app->fonts.strong, 24, ink, inner, cursor, heading, sizeof heading - 1);
    cursor += 40;
    paragraph(app, inner, &cursor, width - card_padding * 2,
              "A2UI rendered by JUI: MSDF text from Noto Sans built on the client, kerning (AV, Tw), wrapping at UAX #14 break chances, "
              "\xCE\x95\xCE\xBB\xCE\xBB\xCE\xB7\xCE\xBD\xCE\xB9\xCE\xBA\xCE\xAC and \xD0\xB1\xD1\x8A\xD0\xBB\xD0\xB3\xD0\xB0\xD1\x80\xD1\x81\xD0\xBA\xD0\xB8 in one atlas.");
    cursor += 14;
    const char label[] = "Type here: Bulgarian layout, dead keys and IME go through xkbcommon and text-input-v3";
    text_at(app, &app->fonts.regular, 12, quiet, inner, cursor, label, sizeof label - 1);
    cursor += 20;
    field(app, inner, cursor, width - card_padding * 2);
    cursor += field_height + 20;
    button(app, inner, cursor);
    char status[160];
    int written = snprintf(status, sizeof status, "pressed %u times \xC2\xB7 pointer %d, %d \xC2\xB7 scale %u/120 \xC2\xB7 buffer %d\xC3\x97%d \xC2\xB7 frame %u",
                           app->clicks, app->pointer.across / pixel, app->pointer.down / pixel, app->size.scale, app->size.buffer_width,
                           app->size.buffer_height, app->frames);
    text_at(app, &app->fonts.regular, 13, quiet, inner + button_width + 16, cursor + 8, status, written > 0 ? (uint32_t)written : 0);
}

void app_paint(struct app_state *app) {
    static struct render_instance storage[app_instance_capacity];
    struct render_surface surface = {(uint32_t)app->size.buffer_width, (uint32_t)app->size.buffer_height, app_atlas_side, app_atlas_side};
    render_list_reset(&app->list, storage, app_instance_capacity, &surface);
    app->hit_count = 0;
    app->missing = 0;
    struct app_hit whole = {0, 0, 0, app->size.width, app->size.height};
    box(app, whole, 0, page, clear);
    title_bar(app);
    card(app);
}

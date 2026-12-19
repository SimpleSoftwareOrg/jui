#include <string.h>

#include "app.h"
#include "core/host/fonts.h"

static const struct render_colour white = {255, 255, 255, 255};
static const struct render_colour line = {217, 217, 217, 255};
static const struct render_colour ink = {0, 0, 0, 224};
static const struct render_colour hover = {0, 0, 0, 15};
static const struct render_colour danger = {232, 17, 35, 255};
static const struct render_colour clear = {0, 0, 0, 0};

static uint8_t chrome_texels[app_chrome_side * app_chrome_side * text_atlas_texel_bytes];
static struct render_instance chrome_storage[app_chrome_instances];

int32_t app_device(const struct app_state *app, int32_t logical) {
    return (int32_t)((int64_t)logical * app->size.scale * app_subpixel / app_scale_unit);
}

int32_t app_title_pixels(const struct app_state *app) {
    return (int32_t)((int64_t)app_title_height * app->size.scale / app_scale_unit);
}

static void one_face(struct app_chrome *chrome, struct text_font *font, uint32_t index) {
    font->count = 1;
    font->faces[0] = &chrome->faces[index];
    font->atlas_faces[0] = text_atlas_add_face(&chrome->atlas, &chrome->faces[index]);
}

bool app_chrome_open(struct app_state *app) {
    struct app_chrome *chrome = &app->chrome;
    struct app_mapped regular = app->files[jui_font_noto_regular];
    struct app_mapped strong = app->files[jui_font_noto_strong];
    if (!text_atlas_reset(&chrome->atlas, chrome_texels, app_chrome_side) || regular.bytes == NULL || strong.bytes == NULL) {
        return false;
    }
    if (!font_open(&chrome->faces[0], regular.bytes, regular.size) || !font_open(&chrome->faces[1], strong.bytes, strong.size)) {
        return false;
    }
    one_face(chrome, &chrome->regular, 0);
    one_face(chrome, &chrome->strong, 1);
    return true;
}

static void box(struct app_state *app, struct app_hit place, struct render_colour fill, struct render_colour border) {
    struct render_box_style style = {{0, 0, 0, 0}, border.alpha == 0 ? 0 : app_device(app, 1), fill, border};
    struct render_area area = {app_device(app, place.left), app_device(app, place.top), app_device(app, place.width), app_device(app, place.height)};
    render_list_box(&app->chrome.list, &area, &style);
}

static void add_hit(struct app_chrome *chrome, uint32_t kind, struct app_hit place) {
    if (chrome->hit_count < app_hit_capacity) {
        place.kind = kind;
        chrome->hits[chrome->hit_count++] = place;
    }
}

static void words(struct app_state *app, const struct text_font *font, struct render_colour colour, struct app_hit place, const char *text) {
    struct text_style style = {font, app_device(app, place.height), colour};
    struct text_span span = {(const uint8_t *)text, (uint32_t)strlen(text)};
    struct text_canvas canvas = {&app->chrome.list, &app->chrome.atlas};
    struct text_pen pen = {app_device(app, place.left), app_device(app, place.top) + text_ascent(&style)};
    app->chrome.missing += text_draw(&canvas, &style, span, pen);
}

static void button(struct app_state *app, int32_t index) {
    static const char *const marks[] = {"\xE2\x80\x93", "", "\xC3\x97"};
    static const uint32_t kinds[] = {hit_minimize, hit_maximize, hit_close};
    struct app_hit place = {0, app->size.width - (3 - index) * app_button_width, 0, app_button_width, app_title_height - 1};
    bool lit = app->chrome.hovered == kinds[index];
    box(app, place, lit ? (kinds[index] == hit_close ? danger : hover) : clear, clear);
    add_hit(&app->chrome, kinds[index], place);
    if (kinds[index] == hit_maximize) {
        box(app, (struct app_hit){0, place.left + 18, 13, 10, 10}, clear, ink);
    } else {
        struct app_hit text = {0, place.left + 17, 7, 0, 16};
        words(app, &app->chrome.regular, lit && kinds[index] == hit_close ? white : ink, text, marks[index]);
    }
}

void app_chrome_paint(struct app_state *app) {
    struct app_chrome *chrome = &app->chrome;
    struct render_surface surface = {(uint32_t)app->size.buffer_width, (uint32_t)app_title_pixels(app), app_chrome_side, app_chrome_side};
    render_list_reset(&chrome->list, chrome_storage, app_chrome_instances, &surface);
    chrome->hit_count = 0;
    chrome->missing = 0;
    struct app_hit bar = {0, 0, 0, app->size.width, app_title_height};
    box(app, bar, white, clear);
    box(app, (struct app_hit){0, 0, app_title_height - 1, app->size.width, 1}, line, clear);
    add_hit(chrome, hit_title, bar);
    words(app, &chrome->strong, ink, (struct app_hit){0, 14, 9, 0, 14}, "JUI \xE2\x80\x94 Linux");
    for (int32_t index = 0; index < 3; index++) {
        button(app, index);
    }
}

uint32_t app_hit_at(const struct app_state *app, int32_t across, int32_t down) {
    for (uint32_t index = app->chrome.hit_count; index > 0; index--) {
        const struct app_hit *hit = &app->chrome.hits[index - 1];
        if (across >= hit->left && down >= hit->top && across < hit->left + hit->width && down < hit->top + hit->height) {
            return hit->kind;
        }
    }
    return hit_none;
}

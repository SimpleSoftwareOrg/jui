#include "app.h"
#include "fonts.h"

struct embedded {
    const unsigned char *bytes;
    unsigned int size;
};

static const struct embedded chunks[app_face_count] = {
    {noto_regular_latin, sizeof noto_regular_latin},   {noto_regular_cyrillic, sizeof noto_regular_cyrillic},
    {noto_regular_greek, sizeof noto_regular_greek},   {noto_semibold_latin, sizeof noto_semibold_latin},
    {noto_semibold_cyrillic, sizeof noto_semibold_cyrillic}, {noto_semibold_greek, sizeof noto_semibold_greek},
};

enum { scripts = 3 };

static void fill_font(struct app_state *app, struct text_font *font, uint32_t first) {
    font->count = scripts;
    for (uint32_t index = 0; index < scripts; index++) {
        font->faces[index] = &app->fonts.faces[first + index];
        font->atlas_faces[index] = text_atlas_add_face(&app->atlas, &app->fonts.faces[first + index]);
    }
}

bool app_fonts_open(struct app_state *app) {
    for (uint32_t index = 0; index < app_face_count; index++) {
        if (!font_open(&app->fonts.faces[index], chunks[index].bytes, chunks[index].size)) {
            return false;
        }
    }
    fill_font(app, &app->fonts.regular, 0);
    fill_font(app, &app->fonts.strong, scripts);
    return true;
}

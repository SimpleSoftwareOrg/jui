#include "core/host/fonts.h"

#include "core/host/host.h"
#include "theme/theme.h"

enum {
    scripts = 3,
    weights = 2,
    families = 2
};

static struct font_face faces[jui_font_file_count];
static struct text_font fonts[families * weights + 1];
static bool opened;

static void build_font(struct text_atlas *atlas, uint32_t font, uint32_t first, uint32_t count) {
    struct text_font *target = &fonts[font];
    target->count = count;
    for (uint32_t i = 0; i < count; i++) {
        target->faces[i] = &faces[first + i];
        target->atlas_faces[i] = atlas != NULL ? text_atlas_add_face(atlas, &faces[first + i]) : 0;
    }
}

bool jui_fonts_open(struct text_atlas *atlas, const JuiFontFile *files, uint32_t count) {
    bool good = files != NULL && count == jui_font_file_count;
    for (uint32_t i = 0; good && i < jui_font_file_count; i++) {
        good = files[i].bytes != NULL && font_open(&faces[i], files[i].bytes, files[i].size);
    }
    for (uint32_t font = 0; good && font < families * weights; font++) {
        build_font(atlas, font, font * scripts, scripts);
    }
    if (good) {
        build_font(atlas, families * weights, jui_font_icons, 1);
    }
    opened = good;
    return good;
}

struct paint_fonts jui_fonts_current(void) {
    if (!opened) {
        struct paint_fonts none = {NULL, NULL, NULL};
        return none;
    }
    uint32_t family = jui_host_theme_id() == JUI_THEME_ID_MATERIAL ? 1 : 0;
    struct paint_fonts chosen = {&fonts[family * weights], &fonts[family * weights + 1], &fonts[families * weights]};
    return chosen;
}

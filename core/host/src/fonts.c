#include "core/host/fonts.h"

#include "core/host/host.h"
#include "theme/theme.h"

enum {
    scripts = 3,
    weights = 2,
    families = 2,
    icon_font = families * weights
};

_Static_assert(scripts + 1 + jui_font_fallback_more_count <= text_face_capacity, "every configured fallback family joins its font");

static struct font_face faces[jui_font_file_count];
static bool present[jui_font_file_count];
static uint32_t atlas_face[jui_font_file_count];
static struct text_font fonts[icon_font + 1];
static struct text_atlas *bound;

static void add_face(struct text_font *target, uint32_t file) {
    if (present[file] && target->count < text_face_capacity) {
        target->faces[target->count] = &faces[file];
        target->atlas_faces[target->count] = atlas_face[file];
        target->count++;
    }
}

static void build_font(uint32_t font, uint32_t first, uint32_t count) {
    fonts[font].count = 0;
    for (uint32_t i = 0; i < count; i++) {
        add_face(&fonts[font], first + i);
    }
}

static void add_fallbacks(struct text_font *target, uint32_t family) {
    add_face(target, family == 0 ? jui_font_noto_fallback : jui_font_roboto_fallback);
    uint32_t more = family == 0 ? jui_font_noto_fallback_more : jui_font_roboto_fallback_more;
    for (uint32_t i = 0; i < jui_font_fallback_more_count; i++) {
        add_face(target, more + i);
    }
}

static void rebuild(void) {
    for (uint32_t font = 0; font < icon_font; font++) {
        build_font(font, font * scripts, scripts);
        add_fallbacks(&fonts[font], font / weights);
    }
    build_font(icon_font, jui_font_icons, 1);
}

void jui_fonts_reset(struct text_atlas *atlas) {
    bound = atlas;
    for (uint32_t i = 0; i < jui_font_file_count; i++) {
        present[i] = false;
    }
    rebuild();
}

bool jui_fonts_add(uint32_t file, const uint8_t *bytes, uint32_t size) {
    if (file >= jui_font_file_count || bytes == NULL || present[file] || !font_open(&faces[file], bytes, size)) {
        return false;
    }
    present[file] = true;
    atlas_face[file] = bound != NULL ? text_atlas_add_face(bound, &faces[file]) : 0;
    rebuild();
    return true;
}

bool jui_fonts_present(uint32_t file) {
    return file < jui_font_file_count && present[file];
}

static const struct text_font *pick(uint32_t font) {
    return fonts[font].count > 0 ? &fonts[font] : NULL;
}

struct paint_fonts jui_fonts_current(void) {
    uint32_t family = jui_host_theme_id() == JUI_THEME_ID_MATERIAL ? 1 : 0;
    struct paint_fonts chosen = {pick(family * weights), pick(family * weights + 1), pick(icon_font)};
    return chosen;
}

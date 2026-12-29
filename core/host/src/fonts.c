#include "core/host/fonts.h"

#include "core/host/host.h"
#include "fallback.h"
#include "theme/theme.h"

enum {
    scripts = 3,
    weights = 2,
    families = 2,
    icon_font = families * weights,
    code_font = icon_font + 1,
    font_count = code_font + families,
    pixel_limit = 65535
};

typedef struct {
    uint32_t first;
    uint32_t count;
} FontPart;

_Static_assert(scripts + 1 + jui_font_fallback_more_count <= text_face_capacity, "every configured fallback family joins its font");
_Static_assert(jui_font_mono_count + scripts + 1 <= text_face_capacity, "a code font holds the mono chunks, its family's regular chunks and a fallback");

static struct font_face faces[jui_font_file_count];
static bool present[jui_font_file_count];
static uint32_t atlas_face[jui_font_file_count];
static struct text_font fonts[font_count];
static struct text_atlas *bound;

__attribute__((noinline, minsize)) static void add_faces(struct text_font *target, FontPart part) {
    for (uint32_t file = part.first; file < part.first + part.count; file++) {
        if (present[file] && target->count < text_face_capacity) {
            target->faces[target->count] = &faces[file];
            target->atlas_faces[target->count] = atlas_face[file];
            target->count++;
        }
    }
}

__attribute__((minsize)) static void add_family(struct text_font *target, uint32_t regular, bool code) {
    bool noto = regular < weights;
    const FontPart parts[] = {
        {jui_font_mono, code ? jui_font_mono_count : 0},
        {regular * scripts, scripts},
        {noto ? jui_font_noto_fallback : jui_font_roboto_fallback, 1},
        {noto ? jui_font_noto_fallback_more : jui_font_roboto_fallback_more, code ? 0 : jui_font_fallback_more_count},
    };
    for (uint32_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        add_faces(target, parts[i]);
    }
}

static void rebuild(void) {
    text_forget();
    for (uint32_t font = 0; font < font_count; font++) {
        bool code = font > icon_font;
        fonts[font].count = 0;
        if (font == icon_font) {
            add_faces(&fonts[font], (FontPart){jui_font_icons, 1});
        } else {
            add_family(&fonts[font], code ? (font - code_font) * weights : font, code);
        }
    }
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

uint32_t fonts_number(const struct text_font *font) {
    uint32_t number = 0;
    while (number < font_count && &fonts[number] != font) {
        number++;
    }
    return number;
}

static const struct text_font *pick(uint32_t font) {
    return fonts[font].count > 0 ? &fonts[font] : NULL;
}

struct paint_fonts jui_fonts_current(void) {
    uint32_t family = jui_host_theme_id() == JUI_THEME_ID_MATERIAL ? 1 : 0;
    struct paint_fonts chosen = {pick(family * weights), pick(family * weights + 1), pick(icon_font), pick(code_font + family)};
    return chosen;
}

int32_t fonts_subpixels(uint32_t pixels_wide) {
    uint32_t bounded = pixels_wide < pixel_limit ? pixels_wide : pixel_limit;
    return (int32_t)(bounded * render_subpixels);
}

struct text_style fonts_style(uint32_t style) {
    struct paint_fonts current = jui_fonts_current();
    const struct render_colour no_colour = {0, 0, 0, 0};
    struct text_style result = {paint_font_of(&current, style), fonts_subpixels(jui_host_token(paint_words_of(style)->size)), no_colour};
    return result;
}

uint32_t fonts_line(uint32_t style) {
    return jui_host_token(paint_words_of(style)->line);
}

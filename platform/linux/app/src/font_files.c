#include "platform/linux/app/src/font_files.h"

#include "core/host/fonts.h"
#include "theme/theme_axes.h"

static const char *const prefixes[app_font_files] = {
    "noto-sans-regular-latin-", "noto-sans-regular-cyrillic-", "noto-sans-regular-greek-", "noto-sans-semibold-latin-",
    "noto-sans-semibold-cyrillic-", "noto-sans-semibold-greek-", "roboto-regular-latin-", "roboto-regular-cyrillic-",
    "roboto-regular-greek-", "roboto-medium-latin-", "roboto-medium-cyrillic-", "roboto-medium-greek-", "icons-material-",
    "noto-sans-mono-regular-latin-", "noto-sans-mono-regular-cyrillic-",
};

_Static_assert(app_font_chunks == jui_font_icons + 1, "the chunks keep the core's file numbers up to the icon font");
_Static_assert(app_font_mono_files == jui_font_mono_count, "every mono chunk has a file");

const char *app_font_prefix(uint32_t file) {
    return file < app_font_files ? prefixes[file] : "";
}

uint32_t app_font_core_file(uint32_t file) {
    if (file < app_font_chunks) {
        return file;
    }
    return file < app_font_files ? jui_font_mono + (file - app_font_chunks) : jui_font_file_count;
}

bool app_font_wanted(uint32_t file, uint32_t theme) {
    uint32_t first = theme == JUI_THEME_ID_MATERIAL ? jui_font_roboto_regular : jui_font_noto_regular;
    bool family = file >= first && file < first + jui_font_roboto_regular;
    return file < app_font_files && (family || file >= jui_font_icons);
}

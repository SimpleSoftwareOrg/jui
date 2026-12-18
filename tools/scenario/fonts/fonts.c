#include "core/core.h"
#include "tools/fonts/chunks/icons_material.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_cyrillic.h"
#include "tools/fonts/chunks/noto_semibold_greek.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"
#include "tools/fonts/chunks/roboto_medium_cyrillic.h"
#include "tools/fonts/chunks/roboto_medium_greek.h"
#include "tools/fonts/chunks/roboto_medium_latin.h"
#include "tools/fonts/chunks/roboto_regular_cyrillic.h"
#include "tools/fonts/chunks/roboto_regular_greek.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

static JuiFontFile files[jui_font_file_count];

static void put(uint32_t index, const unsigned char *bytes, size_t size) {
    files[index].bytes = bytes;
    files[index].size = (uint32_t)size;
}

const JuiFontFile *jui_core_font_files(void) {
    put(0, noto_regular_latin, noto_regular_latin_len);
    put(1, noto_regular_cyrillic, noto_regular_cyrillic_len);
    put(2, noto_regular_greek, noto_regular_greek_len);
    put(3, noto_semibold_latin, noto_semibold_latin_len);
    put(4, noto_semibold_cyrillic, noto_semibold_cyrillic_len);
    put(5, noto_semibold_greek, noto_semibold_greek_len);
    put(6, roboto_regular_latin, roboto_regular_latin_len);
    put(7, roboto_regular_cyrillic, roboto_regular_cyrillic_len);
    put(8, roboto_regular_greek, roboto_regular_greek_len);
    put(9, roboto_medium_latin, roboto_medium_latin_len);
    put(10, roboto_medium_cyrillic, roboto_medium_cyrillic_len);
    put(11, roboto_medium_greek, roboto_medium_greek_len);
    put(12, icons_material, icons_material_len);
    return files;
}

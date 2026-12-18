#include "tools/scenario/fonts/fonts.h"

#include "core/host/fonts.h"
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

static bool add(uint32_t file, const unsigned char *bytes, size_t size) {
    return size <= UINT32_MAX && jui_fonts_add(file, bytes, (uint32_t)size);
}

bool scenario_fonts_load(void) {
    bool good = true;
    good = add(0, noto_regular_latin, noto_regular_latin_len) && good;
    good = add(1, noto_regular_cyrillic, noto_regular_cyrillic_len) && good;
    good = add(2, noto_regular_greek, noto_regular_greek_len) && good;
    good = add(3, noto_semibold_latin, noto_semibold_latin_len) && good;
    good = add(4, noto_semibold_cyrillic, noto_semibold_cyrillic_len) && good;
    good = add(5, noto_semibold_greek, noto_semibold_greek_len) && good;
    good = add(6, roboto_regular_latin, roboto_regular_latin_len) && good;
    good = add(7, roboto_regular_cyrillic, roboto_regular_cyrillic_len) && good;
    good = add(8, roboto_regular_greek, roboto_regular_greek_len) && good;
    good = add(9, roboto_medium_latin, roboto_medium_latin_len) && good;
    good = add(10, roboto_medium_cyrillic, roboto_medium_cyrillic_len) && good;
    good = add(11, roboto_medium_greek, roboto_medium_greek_len) && good;
    good = add(12, icons_material, icons_material_len) && good;
    return good;
}

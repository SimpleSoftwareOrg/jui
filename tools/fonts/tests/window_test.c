#include <stdio.h>

#include "core/core.h"
#include "ctest/ctest.h"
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

enum { chunks = 7, alignment = 8 };

static size_t room_for(const char *family, const size_t *const *lengths) {
    size_t room = 0;
    for (size_t i = 0; i < chunks; i++) {
        room += (*lengths[i] + alignment - 1) / alignment * alignment;
    }
    (void)fprintf(stderr, "%s: %zu of %d bytes\n", family, room, jui_core_font_window_bytes);
    return room;
}

static void every_theme_has_room_for_all_its_fonts_on_the_web(ctest_t *test) {
    const size_t *const noto[chunks] = {&noto_regular_latin_len, &noto_regular_cyrillic_len, &noto_regular_greek_len, &noto_semibold_latin_len,
                                        &noto_semibold_cyrillic_len, &noto_semibold_greek_len, &icons_material_len};
    const size_t *const roboto[chunks] = {&roboto_regular_latin_len, &roboto_regular_cyrillic_len, &roboto_regular_greek_len, &roboto_medium_latin_len,
                                          &roboto_medium_cyrillic_len, &roboto_medium_greek_len, &icons_material_len};
    CHECK(test, room_for("noto-sans", noto) <= jui_core_font_window_bytes);
    CHECK(test, room_for("roboto", roboto) <= jui_core_font_window_bytes);
}

CTEST_SUITE("window",
            { "every_theme_has_room_for_all_its_fonts_on_the_web", every_theme_has_room_for_all_its_fonts_on_the_web })

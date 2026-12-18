#include "ctest/ctest.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "text/glyph/glyph.h"
#include "tools/fonts/probe/probe.h"

enum { chunk_count = 13, tile_bytes = msdf_texel_capacity * msdf_channels };

static const char *const titles[chunk_count] = {
    "noto_regular_latin",  "noto_regular_cyrillic",  "noto_regular_greek",  "noto_semibold_latin",
    "noto_semibold_cyrillic", "noto_semibold_greek", "roboto_regular_latin", "roboto_regular_cyrillic",
    "roboto_regular_greek", "roboto_medium_latin",   "roboto_medium_cyrillic", "roboto_medium_greek", "icons_material",
};

static struct font_face face;
static struct glyph_job job;
static uint8_t pixels[tile_bytes];

static void every_glyph_of_every_chunk_matches_its_reference(ctest_t *test) {
    for (uint32_t index = 0; index < chunk_count; index++) {
        uint64_t digest = probe_digest(index);
        if (digest != probe_expected(index)) {
            CHECK_EQ_STR(test, titles[index], "");
        }
        CHECK_EQ_U64(test, digest, probe_expected(index));
    }
}

static void a_space_has_an_advance_and_no_ink(ctest_t *test) {
    CHECK(test, font_open(&face, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    glyph_open(&job, &face, 32.0, 4.0);
    CHECK(test, glyph_measure(&job, font_glyph(&face, ' ')));
    CHECK(test, !job.box.inked && job.box.advance > 0);
    CHECK(test, !glyph_render(&job, pixels, 0));
}

static void a_letter_fits_its_tile(ctest_t *test) {
    CHECK(test, font_open(&face, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    glyph_open(&job, &face, 32.0, 4.0);
    CHECK(test, glyph_measure(&job, font_glyph(&face, 'H')));
    CHECK(test, job.box.inked && job.box.width > 20 && job.box.height > 25);
    CHECK(test, job.box.width * job.box.height <= msdf_texel_capacity);
    CHECK(test, job.box.plane_left < job.box.plane_right && job.box.plane_bottom < 0.0);
    CHECK(test, glyph_render(&job, pixels, job.box.width * msdf_channels));
}

CTEST_SUITE("glyph",
            { "every_glyph_of_every_chunk_matches_its_reference", every_glyph_of_every_chunk_matches_its_reference },
            { "a_space_has_an_advance_and_no_ink", a_space_has_an_advance_and_no_ink },
            { "a_letter_fits_its_tile", a_letter_fits_its_tile })

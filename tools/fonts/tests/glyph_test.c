#include "ctest/ctest.h"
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
#include "text/glyph/glyph.h"

enum { tile_bytes = msdf_texel_capacity * msdf_channels };

struct chunk {
    const char *title;
    const unsigned char *bytes;
    const size_t *size;
    uint64_t digest;
};

static const uint64_t digest_basis = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;
static struct font_face face;
static struct glyph_job job;
static uint8_t pixels[tile_bytes];

static struct chunk chunks[] = {
    {"noto_sans_regular_latin", noto_regular_latin, &noto_regular_latin_len, 0x4187527614d8a801u},
    {"noto_sans_regular_cyrillic", noto_regular_cyrillic, &noto_regular_cyrillic_len, 0xcd235c9a841d8fc7u},
    {"noto_sans_regular_greek", noto_regular_greek, &noto_regular_greek_len, 0x417c2d960cc61802u},
    {"noto_sans_semibold_latin", noto_semibold_latin, &noto_semibold_latin_len, 0xc90bd0ff34660bdfu},
    {"noto_sans_semibold_cyrillic", noto_semibold_cyrillic, &noto_semibold_cyrillic_len, 0x55052df7be964052u},
    {"noto_sans_semibold_greek", noto_semibold_greek, &noto_semibold_greek_len, 0x707e76938373185du},
    {"roboto_regular_latin", roboto_regular_latin, &roboto_regular_latin_len, 0xab65e21292b4f93du},
    {"roboto_regular_cyrillic", roboto_regular_cyrillic, &roboto_regular_cyrillic_len, 0x5b5546da4fb50627u},
    {"roboto_regular_greek", roboto_regular_greek, &roboto_regular_greek_len, 0x336403109ea4ea9du},
    {"roboto_medium_latin", roboto_medium_latin, &roboto_medium_latin_len, 0xa878b7db937d401du},
    {"roboto_medium_cyrillic", roboto_medium_cyrillic, &roboto_medium_cyrillic_len, 0x504bedf315d5390fu},
    {"roboto_medium_greek", roboto_medium_greek, &roboto_medium_greek_len, 0x1939c5e409285a28u},
};

static uint64_t digest_bytes(uint64_t digest, const void *bytes, size_t count) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < count; index++) {
        digest = (digest ^ data[index]) * digest_prime;
    }
    return digest;
}

static uint64_t digest_glyph(uint64_t digest, uint32_t glyph, bool *failed) {
    *failed = !glyph_measure(&job, glyph);
    const struct glyph_box *box = &job.box;
    const double planes[] = {box->plane_left, box->plane_bottom, box->plane_right, box->plane_top};
    const int32_t sizes[] = {box->width, box->height, box->advance, box->inked ? 1 : 0};
    digest = digest_bytes(digest_bytes(digest, planes, sizeof planes), sizes, sizeof sizes);
    if (*failed || !job.box.inked) {
        return digest;
    }
    *failed = !glyph_render(&job, pixels, job.box.width * msdf_channels);
    return digest_bytes(digest, pixels, (size_t)(job.box.width * job.box.height * msdf_channels));
}

static void every_glyph_of_every_chunk_matches_its_reference(ctest_t *test) {
    for (size_t index = 0; index < sizeof chunks / sizeof chunks[0]; index++) {
        CHECK(test, font_open(&face, chunks[index].bytes, (uint32_t)*chunks[index].size));
        glyph_open(&job, &face, 32.0, 4.0);
        uint64_t digest = digest_basis;
        uint32_t failures = 0;
        for (uint32_t glyph = 0; glyph < face.glyph_count; glyph++) {
            bool failed = false;
            digest = digest_glyph(digest, glyph, &failed);
            failures += failed ? 1u : 0u;
        }
        CHECK_EQ_U64(test, failures, 0);
        if (digest != chunks[index].digest) {
            CHECK_EQ_STR(test, chunks[index].title, "");
        }
        CHECK_EQ_U64(test, digest, chunks[index].digest);
    }
}

static void a_space_has_an_advance_and_no_ink(ctest_t *test) {
    CHECK(test, font_open(&face, chunks[0].bytes, (uint32_t)*chunks[0].size));
    glyph_open(&job, &face, 32.0, 4.0);
    CHECK(test, glyph_measure(&job, font_glyph(&face, ' ')));
    CHECK(test, !job.box.inked && job.box.advance > 0);
    CHECK(test, !glyph_render(&job, pixels, 0));
}

static void a_letter_fits_its_tile(ctest_t *test) {
    CHECK(test, font_open(&face, chunks[0].bytes, (uint32_t)*chunks[0].size));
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

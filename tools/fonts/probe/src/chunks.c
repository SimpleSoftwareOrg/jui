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
#include "tools/fonts/chunks/icons_material.h"
#include "internal.h"

const struct probe_chunk probe_chunks[probe_chunk_count] = {
    {noto_regular_latin, &noto_regular_latin_len, 0x4bd2c26363aa5a92u},
    {noto_regular_cyrillic, &noto_regular_cyrillic_len, 0x366a280436aba2b2u},
    {noto_regular_greek, &noto_regular_greek_len, 0xc2edd1459df29267u},
    {noto_semibold_latin, &noto_semibold_latin_len, 0x1969dd86d0cf82d0u},
    {noto_semibold_cyrillic, &noto_semibold_cyrillic_len, 0xfe4de7e562ceb92fu},
    {noto_semibold_greek, &noto_semibold_greek_len, 0xe3c5f6785b0067a0u},
    {roboto_regular_latin, &roboto_regular_latin_len, 0x66c7278b72e6525fu},
    {roboto_regular_cyrillic, &roboto_regular_cyrillic_len, 0xbde4f0078fba5558u},
    {roboto_regular_greek, &roboto_regular_greek_len, 0x9635b610d6896938u},
    {roboto_medium_latin, &roboto_medium_latin_len, 0xba86a6db910242d5u},
    {roboto_medium_cyrillic, &roboto_medium_cyrillic_len, 0x3f8b0a5609a8a69du},
    {roboto_medium_greek, &roboto_medium_greek_len, 0x353398e3b6b485aeu},
    {icons_material, &icons_material_len, 0xaaf640471e1d6a98u},
};

static uint64_t digest_bytes(uint64_t digest, const void *bytes, size_t count) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < count; index++) {
        digest = (digest ^ data[index]) * probe_digest_prime;
    }
    return digest;
}

static uint64_t digest_glyph(struct probe_glyphs *work, uint64_t digest, uint32_t glyph) {
    work->failed = !glyph_measure(&work->job, glyph) || work->failed;
    const struct glyph_box *box = &work->job.box;
    const double planes[] = {box->plane_left, box->plane_bottom, box->plane_right, box->plane_top};
    const int32_t sizes[] = {box->width, box->height, box->advance, box->inked ? 1 : 0};
    digest = digest_bytes(digest_bytes(digest, planes, sizeof planes), sizes, sizeof sizes);
    if (!box->inked) {
        return digest;
    }
    work->failed = !glyph_render(&work->job, work->pixels, box->width * msdf_channels) || work->failed;
    return digest_bytes(digest, work->pixels, (size_t)(box->width * box->height * msdf_channels));
}

uint64_t probe_chunk_digest(struct probe_glyphs *work, uint32_t index) {
    const struct probe_chunk *chunk = &probe_chunks[index];
    if (!font_open(&work->face, chunk->bytes, (uint32_t)*chunk->size)) {
        return 0;
    }
    glyph_open(&work->job, &work->face, probe_em_texels, probe_range_texels);
    work->failed = false;
    uint64_t digest = probe_digest_basis;
    for (uint32_t glyph = 0; glyph < work->face.glyph_count; glyph++) {
        digest = digest_glyph(work, digest, glyph);
    }
    return work->failed ? 0 : digest;
}

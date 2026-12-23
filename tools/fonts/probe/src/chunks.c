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
    {noto_regular_latin, &noto_regular_latin_len, 0xa6efcbbeea070ef3u},
    {noto_regular_cyrillic, &noto_regular_cyrillic_len, 0xcd235c9a841d8fc7u},
    {noto_regular_greek, &noto_regular_greek_len, 0x417c2d960cc61802u},
    {noto_semibold_latin, &noto_semibold_latin_len, 0xbb70e847e5ac17aau},
    {noto_semibold_cyrillic, &noto_semibold_cyrillic_len, 0x55052df7be964052u},
    {noto_semibold_greek, &noto_semibold_greek_len, 0x707e76938373185du},
    {roboto_regular_latin, &roboto_regular_latin_len, 0x350a4ceec077dd7du},
    {roboto_regular_cyrillic, &roboto_regular_cyrillic_len, 0x5b5546da4fb50627u},
    {roboto_regular_greek, &roboto_regular_greek_len, 0x336403109ea4ea9du},
    {roboto_medium_latin, &roboto_medium_latin_len, 0x8846a01c66d1c80fu},
    {roboto_medium_cyrillic, &roboto_medium_cyrillic_len, 0x504bedf315d5390fu},
    {roboto_medium_greek, &roboto_medium_greek_len, 0x1939c5e409285a28u},
    {icons_material, &icons_material_len, 0x0e5619604944667au},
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

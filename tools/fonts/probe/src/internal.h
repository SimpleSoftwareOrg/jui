#ifndef JUI_TOOLS_FONTS_PROBE_INTERNAL_H
#define JUI_TOOLS_FONTS_PROBE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "text/layout/layout.h"
#include "tools/fonts/probe/probe.h"

enum { probe_chunk_count = 13, probe_sample_count = 10, probe_tile_bytes = msdf_texel_capacity * msdf_channels };

static const uint64_t probe_digest_basis = 14695981039346656037u;
static const uint64_t probe_digest_prime = 1099511628211u;
static const double probe_em_texels = 32.0;
static const double probe_range_texels = 4.0;

struct probe_chunk {
    const unsigned char *bytes;
    const size_t *size;
    uint64_t digest;
};

struct probe_glyphs {
    struct font_face face;
    struct glyph_job job;
    uint8_t pixels[probe_tile_bytes];
    bool failed;
};

extern const struct probe_chunk probe_chunks[probe_chunk_count];
extern const uint64_t probe_samples[probe_sample_count];

uint64_t probe_chunk_digest(struct probe_glyphs *work, uint32_t index);
uint64_t probe_sample_digest(uint32_t index);
uint64_t probe_icons_digest(void);
uint64_t probe_components_digest(int32_t scale);

#endif

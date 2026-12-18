#include "internal.h"

static struct probe_glyphs work;

uint32_t probe_count(void) {
    return probe_chunk_count + probe_sample_count;
}

uint64_t probe_digest(uint32_t index) {
    if (index < probe_chunk_count) {
        return probe_chunk_digest(&work, index);
    }
    return index < probe_count() ? probe_sample_digest(index - probe_chunk_count) : 0;
}

uint64_t probe_expected(uint32_t index) {
    if (index < probe_chunk_count) {
        return probe_chunks[index].digest;
    }
    return index < probe_count() ? probe_samples[index - probe_chunk_count] : 0;
}

uint32_t probe_failures(void) {
    uint32_t failures = 0;
    for (uint32_t index = 0; index < probe_count(); index++) {
        failures += probe_digest(index) == probe_expected(index) ? 0u : 1u;
    }
    return failures;
}

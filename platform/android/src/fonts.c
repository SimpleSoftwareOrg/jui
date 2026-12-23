#include <pthread.h>
#include <string.h>

#include "core/host/fonts.h"
#include "internal.h"
#include "platform/native/driver/driver.h"

enum fonts_constants { fonts_attempts = 3, fonts_pause_seconds = 2, fonts_micros_per_second = 1000000, fonts_decision_capacity = 64, fonts_visible_first = 0x20 };

enum fonts_directory { directory_count_offset = 4, directory_first_record = 12, directory_record_bytes = 16, colour_tag_count = 4 };

static const uint32_t colour_tags[colour_tag_count] = {0x434F4C52u, 0x43424454u, 0x73626978u, 0x53564720u};

enum fonts_verdict { verdict_unknown = 0, verdict_system = 1, verdict_tofu = 2 };

_Static_assert(jui_font_roboto_strong - jui_font_roboto_regular == android_script_count, "chunks follow the core's file order");

static const uint8_t replacement[] = {0xEF, 0xBF, 0xBD};

struct fonts_decision {
    uint32_t codepoint;
    uint32_t verdict;
};

struct fonts_state {
    pthread_mutex_t lock;
    bool started;
    uint32_t rounds;
    uint64_t retry_at;
    bool ready;
    bool attached;
    bool chunk_open[android_chunk_count];
    struct android_mapped chunk_files[android_chunk_count];
    struct font_face chunk_faces[android_chunk_count];
    struct android_mapped system_file;
    struct font_face system_face;
    struct font_outline outline;
    bool system_open;
    char system_path[android_path_bytes];
    char candidate[android_path_bytes];
    struct text_font regular;
    struct text_font medium;
    struct fonts_decision decisions[fonts_decision_capacity];
    uint32_t decision_count;
};

static struct fonts_state fonts = {.lock = PTHREAD_MUTEX_INITIALIZER};

static void lock(void) {
    if (pthread_mutex_lock(&fonts.lock) != 0) {
        android_note("fonts lock failed", 0, 0);
    }
}

static void unlock(void) {
    if (pthread_mutex_unlock(&fonts.lock) != 0) {
        android_note("fonts unlock failed", 0, 0);
    }
}

static bool open_chunk(uint32_t index) {
    struct android_mapped *file = &fonts.chunk_files[index];
    if (!android_chunk_load(&android_chunks[index], file)) {
        return false;
    }
    if (!font_open(&fonts.chunk_faces[index], file->bytes, file->size)) {
        android_note_text("font chunk unreadable", (const uint8_t *)android_chunks[index].name, (uint32_t)strlen(android_chunks[index].name), 0);
        android_unmap(file);
        return false;
    }
    return true;
}

static uint32_t load_round(void) {
    uint32_t opened = 0;
    for (uint32_t index = 0; index < android_chunk_count; index++) {
        if (!fonts.chunk_open[index]) {
            fonts.chunk_open[index] = open_chunk(index);
        }
        opened += fonts.chunk_open[index] ? 1u : 0u;
    }
    return opened;
}

static uint64_t now_seconds(void) {
    return android_now_micros() / fonts_micros_per_second;
}

uint64_t android_fonts_next_at(void) {
    return fonts.started && !fonts.ready ? fonts.retry_at * fonts_micros_per_second : UINT64_MAX;
}

bool android_fonts_step(void) {
    if (!fonts.started || fonts.ready || now_seconds() < fonts.retry_at) {
        return false;
    }
    uint32_t opened = load_round();
    fonts.rounds++;
    fonts.retry_at = now_seconds() + fonts_pause_seconds;
    if (opened < android_chunk_count && fonts.rounds < fonts_attempts) {
        return true;
    }
    lock();
    fonts.ready = true;
    unlock();
    android_note("font chunks ready, of", opened, android_chunk_count);
    android_thread_post(lifecycle_redraw, 0, 0);
    return true;
}

void android_fonts_start(ANativeActivity *activity) {
    if (fonts.started) {
        return;
    }
    if (!android_cache_start(activity)) {
        android_note("font cache unavailable: system fonts only", 0, 0);
    }
    fonts.started = true;
}

bool android_fonts_ready(void) {
    lock();
    bool ready = fonts.ready;
    unlock();
    return ready;
}

static void fill_font(struct text_atlas *atlas, struct text_font *font, uint32_t first) {
    font->count = 0;
    for (uint32_t index = first; index < first + android_script_count; index++) {
        uint32_t atlas_face = fonts.chunk_open[index] ? text_atlas_add_face(atlas, &fonts.chunk_faces[index]) : text_atlas_face_capacity;
        if (atlas_face < text_atlas_face_capacity) {
            font->faces[font->count] = &fonts.chunk_faces[index];
            font->atlas_faces[font->count] = atlas_face;
            font->count++;
        }
    }
}

bool android_fonts_attach(struct text_atlas *atlas) {
    if (fonts.attached || !android_fonts_ready()) {
        return fonts.attached;
    }
    fill_font(atlas, &fonts.regular, 0);
    fill_font(atlas, &fonts.medium, android_script_count);
    fonts.attached = true;
    return true;
}

static bool hand(uint32_t file, const struct android_mapped *mapped) {
    bool added = jui_fonts_add(file, mapped->bytes, mapped->size);
    if (added) {
        driver_font_noted(file, mapped->bytes, mapped->size);
    }
    return added;
}

uint32_t android_fonts_to_core(void) {
    uint32_t given = 0;
    for (uint32_t index = 0; index < android_chunk_count && android_fonts_ready(); index++) {
        const struct android_mapped *file = &fonts.chunk_files[index];
        bool open = fonts.chunk_open[index];
        given += open && hand(jui_font_roboto_regular + index, file) ? 1u : 0u;
    }
    return given;
}

const struct text_font *android_font_regular(void) {
    return &fonts.regular;
}

const struct text_font *android_font_medium(void) {
    return &fonts.medium;
}

static bool in_chunks(uint32_t codepoint) {
    for (uint32_t index = 0; index < android_script_count; index++) {
        if (fonts.chunk_open[index] && font_glyph(&fonts.chunk_faces[index], codepoint) != 0) {
            return true;
        }
    }
    return false;
}

static void install(struct text_font *font, uint32_t atlas_face) {
    if (font->count < text_face_capacity) {
        font->faces[font->count] = &fonts.system_face;
        font->atlas_faces[font->count] = atlas_face;
        font->count++;
    }
}

static bool coloured(const struct font_face *face) {
    uint32_t count = font_read16(face, directory_count_offset);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t tag = font_read32(face, directory_first_record + index * directory_record_bytes);
        for (uint32_t known = 0; known < colour_tag_count; known++) {
            if (tag == colour_tags[known]) {
                return true;
            }
        }
    }
    return false;
}

static bool drawable(uint32_t codepoint) {
    uint32_t glyph = font_glyph(&fonts.system_face, codepoint);
    return glyph != 0 && font_read_outline(&fonts.system_face, glyph, &fonts.outline);
}

static uint32_t atlas_face_of(struct text_atlas *atlas, uint32_t codepoint) {
    bool usable = font_open(&fonts.system_face, fonts.system_file.bytes, fonts.system_file.size) && !coloured(&fonts.system_face) &&
                  drawable(codepoint);
    if (!usable) {
        return text_atlas_face_capacity;
    }
    return atlas == NULL ? 0 : text_atlas_add_face(atlas, &fonts.system_face);
}

static bool adopt(struct text_atlas *atlas, uint32_t codepoint) {
    if (!android_map_file(fonts.candidate, &fonts.system_file)) {
        return false;
    }
    uint32_t atlas_face = atlas_face_of(atlas, codepoint);
    if (atlas_face == text_atlas_face_capacity) {
        android_note_text("font fallback unusable", (const uint8_t *)fonts.candidate, (uint32_t)strlen(fonts.candidate), codepoint);
        android_unmap(&fonts.system_file);
        return false;
    }
    memcpy(fonts.system_path, fonts.candidate, sizeof fonts.system_path);
    fonts.system_open = true;
    if (atlas != NULL) {
        install(&fonts.regular, atlas_face);
        install(&fonts.medium, atlas_face);
    }
    return true;
}

static uint32_t decide(struct text_atlas *atlas, uint32_t codepoint) {
    bool held = fonts.system_open && drawable(codepoint);
    bool matched = held || android_match(codepoint, fonts.candidate, sizeof fonts.candidate);
    if (held || (matched && !fonts.system_open && adopt(atlas, codepoint))) {
        android_note_text("font fallback system", (const uint8_t *)fonts.system_path, (uint32_t)strlen(fonts.system_path), codepoint);
        return verdict_system;
    }
    if (matched && fonts.system_open && strcmp(fonts.candidate, fonts.system_path) != 0) {
        android_note_text("font fallback slot taken, wanted", (const uint8_t *)fonts.candidate, (uint32_t)strlen(fonts.candidate), codepoint);
    }
    android_note_codepoint("font fallback tofu", codepoint);
    return verdict_tofu;
}

static uint32_t recall(uint32_t codepoint) {
    for (uint32_t index = 0; index < fonts.decision_count; index++) {
        if (fonts.decisions[index].codepoint == codepoint) {
            return fonts.decisions[index].verdict;
        }
    }
    return verdict_unknown;
}

static bool covered(struct text_atlas *atlas, uint32_t codepoint) {
    if (codepoint < fonts_visible_first || in_chunks(codepoint)) {
        return true;
    }
    uint32_t verdict = recall(codepoint);
    if (verdict == verdict_unknown && fonts.decision_count < fonts_decision_capacity) {
        verdict = decide(atlas, codepoint);
        fonts.decisions[fonts.decision_count] = (struct fonts_decision){codepoint, verdict};
        fonts.decision_count++;
    }
    return verdict == verdict_system;
}

uint32_t android_fonts_cover(struct text_atlas *atlas, struct text_span text, uint8_t *shown, uint32_t capacity) {
    uint32_t used = 0;
    for (uint32_t offset = 0; offset < text.length;) {
        uint32_t start = offset;
        uint32_t codepoint = text_decode(text, &offset);
        bool kept = covered(atlas, codepoint);
        uint32_t size = kept ? offset - start : (uint32_t)sizeof replacement;
        if (capacity - used < size) {
            break;
        }
        memcpy(shown + used, kept ? text.bytes + start : replacement, size);
        used += size;
    }
    return used;
}

bool android_fonts_fallback_found(struct text_span text) {
    for (uint32_t offset = 0; offset < text.length && !fonts.system_open;) {
        (void)covered(NULL, text_decode(text, &offset));
    }
    return fonts.system_open;
}

bool android_fonts_fallback_to_core(void) {
    return fonts.system_open && hand(jui_font_roboto_fallback, &fonts.system_file);
}

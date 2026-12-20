#include <string.h>

#include "runner.h"

enum {
    saved_capacity = 65536
};

static uint8_t saved_bytes[saved_capacity];
static uint8_t saved_name[jui_save_name_bytes];
static uint32_t saved_length;
static uint32_t name_length;
static bool begun;
static bool ended;

void runner_saved_reset(void) {
    begun = false;
    ended = false;
    saved_length = 0;
    name_length = 0;
}

static void copy_name(JuiBytes name) {
    runner_saved_reset();
    begun = true;
    name_length = name.length < jui_save_name_bytes ? name.length : jui_save_name_bytes;
    if (name_length > 0) {
        memcpy(saved_name, name.bytes, name_length);
    }
}

void runner_saved_take(JuiEngine *engine) {
    JuiSaveChunk chunk = jui_engine_save_take(engine);
    if ((chunk.flags & jui_save_begun) != 0) {
        copy_name(chunk.name);
    }
    uint32_t room = saved_capacity - saved_length;
    uint32_t taken = chunk.bytes.length < room ? chunk.bytes.length : room;
    if (taken > 0) {
        memcpy(saved_bytes + saved_length, chunk.bytes.bytes, taken);
    }
    saved_length += taken;
    ended = ended || (chunk.flags & jui_save_ended) != 0;
}

bool runner_saved_dump(FILE *file) {
    if (!begun) {
        return true;
    }
    bool done = fprintf(file, "saved %u ", ended ? 1U : 0U) > 0;
    for (uint32_t i = 0; i < name_length && done; i++) {
        done = fprintf(file, "%02x", saved_name[i]) > 0;
    }
    done = done && fputc(' ', file) != EOF;
    return done && runner_hex(file, saved_bytes, saved_length);
}

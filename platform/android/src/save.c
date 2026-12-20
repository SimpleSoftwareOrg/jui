#include "core/frame/calls.h"
#include "internal.h"
#include "platform/native/save/save.h"

struct save_state {
    struct native_save file;
    uint32_t mime;
    uint32_t handed;
};

static struct save_state saving;

void android_save_chunk(const JuiSaveChunk *chunk) {
    const char *folder = android_cache_saves();
    if ((chunk->flags & jui_save_begun) != 0) {
        saving.mime = chunk->mime;
    }
    if (folder[0] == 0 || !native_save_chunk(&saving.file, folder, chunk)) {
        android_note("save chunk not written, bytes and flags", chunk->bytes.length, chunk->flags);
        return;
    }
    if (saving.file.saved != saving.handed) {
        saving.handed = saving.file.saved;
        android_ime_save(saving.file.path, saving.mime);
    }
}

#include "platform/native/save/save.h"

#include <string.h>

static const char fallback_name[] = "jui-save";
static const char downloads[] = "/Downloads";

static bool fits(uint32_t used, size_t more, uint32_t capacity) {
    return more < capacity && used < capacity - more;
}

bool native_save_folder(const char *chosen, const char *home, char *folder, uint32_t capacity) {
    bool own = chosen != NULL && chosen[0] == '/';
    const char *base = own ? chosen : home;
    const char *tail = own ? "" : downloads;
    if (base == NULL || base[0] != '/' || !fits((uint32_t)strlen(base), strlen(tail), capacity)) {
        return false;
    }
    return snprintf(folder, capacity, "%s%s", base, tail) > 0;
}

static char safe(uint8_t byte, uint32_t index) {
    bool hidden = index == 0 && byte == '.';
    return byte == '/' || byte < ' ' || hidden ? '_' : (char)byte;
}

bool native_save_path(const char *folder, JuiBytes name, char *path, uint32_t capacity) {
    uint32_t used = (uint32_t)strlen(folder);
    uint32_t length = name.length > 0 ? name.length : (uint32_t)strlen(fallback_name);
    if (!fits(used, length + 1u, capacity)) {
        return false;
    }
    memcpy(path, folder, used);
    path[used] = '/';
    for (uint32_t i = 0; i < length; i++) {
        path[used + 1 + i] = name.length > 0 ? safe(name.bytes[i], i) : fallback_name[i];
    }
    path[used + 1 + length] = 0;
    return true;
}

static bool open_file(struct native_save *save, const char *folder, JuiBytes name) {
    if (save->file != NULL && fclose(save->file) != 0) {
        save->file = NULL;
    }
    save->file = NULL;
    save->written = 0;
    if (native_save_path(folder, name, save->path, sizeof save->path)) {
        save->file = fopen(save->path, "wb");
    }
    return save->file != NULL;
}

bool native_save_chunk(struct native_save *save, const char *folder, const JuiSaveChunk *chunk) {
    bool open = (chunk->flags & jui_save_begun) == 0 || open_file(save, folder, chunk->name);
    size_t length = chunk->bytes.length;
    bool wrote = save->file != NULL && (length == 0 || fwrite(chunk->bytes.bytes, 1, length, save->file) == length);
    save->written += wrote ? (uint32_t)length : 0u;
    if ((chunk->flags & jui_save_ended) == 0 || save->file == NULL) {
        return open && wrote;
    }
    bool closed = fclose(save->file) == 0;
    save->file = NULL;
    save->saved += closed && wrote ? 1u : 0u;
    return open && wrote && closed;
}

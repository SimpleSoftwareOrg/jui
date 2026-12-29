#define _GNU_SOURCE 1

#include "platform/native/save/save.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

enum { save_file_mode = 0666 };

static const char fallback_name[] = "jui-save";
static const char downloads[] = "/Downloads";

static bool fits(uint32_t used, size_t more, uint32_t capacity) {
    return more < capacity && used < capacity - more;
}

bool native_save_folder(const char *chosen, const char *home, char *folder, uint32_t capacity) {
    bool own = chosen != NULL && chosen[0] == '/';
    const char *base = own ? chosen : home;
    const char *tail = own ? "" : downloads;
    size_t base_length = base == NULL ? 0 : strlen(base);
    size_t tail_length = strlen(tail);
    if (base == NULL || base[0] != '/' || !fits((uint32_t)base_length, tail_length, capacity)) {
        return false;
    }
    memcpy(folder, base, base_length);
    memcpy(folder + base_length, tail, tail_length + 1);
    return true;
}

static char safe(uint8_t byte, uint32_t index) {
    bool hidden = index == 0 && byte == '.';
    return byte == '/' || byte < ' ' || hidden ? '_' : (char)byte;
}

__attribute__((noinline, minsize)) bool native_save_path(const char *folder, JuiBytes name, char *path, uint32_t capacity) {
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

static bool write_all(int descriptor, const uint8_t *bytes, size_t length) {
    size_t written = 0;
    while (written < length) {
        ssize_t count = write(descriptor, bytes + written, length - written);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        written += (size_t)count;
    }
    return true;
}

static bool open_file(struct native_save *save, const char *folder, JuiBytes name) {
    if (save->slot > 0) {
        (void)close(save->slot - 1);
        save->slot = 0;
    }
    save->written = 0;
    if (native_save_path(folder, name, save->path, sizeof save->path)) {
        save->slot = open(save->path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, save_file_mode) + 1;
    }
    return save->slot > 0;
}

__attribute__((minsize)) bool native_save_chunk(struct native_save *save, const char *folder, const JuiSaveChunk *chunk) {
    bool open_ok = (chunk->flags & jui_save_begun) == 0 || open_file(save, folder, chunk->name);
    size_t length = chunk->bytes.length;
    bool wrote = save->slot > 0 && write_all(save->slot - 1, chunk->bytes.bytes, length);
    save->written += wrote ? (uint32_t)length : 0u;
    if ((chunk->flags & jui_save_ended) == 0 || save->slot <= 0) {
        return open_ok && wrote;
    }
    bool closed = close(save->slot - 1) == 0;
    save->slot = 0;
    save->saved += closed && wrote ? 1u : 0u;
    return open_ok && wrote && closed;
}

#ifndef JUI_PLATFORM_NATIVE_SAVE_SAVE_H
#define JUI_PLATFORM_NATIVE_SAVE_SAVE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "core/frame/calls.h"

enum { native_save_path_bytes = 1024 };

struct native_save {
    FILE *file;
    char path[native_save_path_bytes];
    uint32_t written;
    uint32_t saved;
};

bool native_save_folder(const char *chosen, const char *home, char *folder, uint32_t capacity);
bool native_save_path(const char *folder, JuiBytes name, char *path, uint32_t capacity);
bool native_save_chunk(struct native_save *save, const char *folder, const JuiSaveChunk *chunk);

#endif

#include "platform/linux/app/src/replay_read.h"

#include <stdio.h>

bool replay_read_whole(const char *path, uint8_t *out, uint32_t capacity, uint32_t *length) {
    FILE *file = path != NULL ? fopen(path, "rb") : NULL;
    if (file == NULL) {
        return false;
    }
    size_t read = fread(out, 1, capacity, file);
    bool whole = fgetc(file) == EOF && ferror(file) == 0;
    fclose(file);
    *length = (uint32_t)read;
    return whole;
}

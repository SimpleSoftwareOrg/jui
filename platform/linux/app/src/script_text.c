#include "platform/linux/app/src/script_text.h"

#include <string.h>
#include <sys/stat.h>

#include "platform/linux/app/src/app.h"

bool script_text_open(struct script_text *text, const char *path) {
    struct stat facts;
    *text = (struct script_text){NULL, 0, 0, 0};
    if (stat(path, &facts) != 0 || !S_ISREG(facts.st_mode)) {
        return false;
    }
    struct app_mapped file = app_map_path(path);
    text->bytes = (const char *)file.bytes;
    text->length = file.size;
    return file.bytes != NULL || facts.st_size == 0;
}

bool script_text_next(struct script_text *text, struct script_line *line) {
    if (text->offset >= text->length) {
        return false;
    }
    const char *start = text->bytes + text->offset;
    uint32_t left = text->length - text->offset;
    const char *end = memchr(start, '\n', left);
    *line = (struct script_line){start, end != NULL ? (uint32_t)(end - start) : left};
    text->offset += line->length + 1;
    text->line++;
    return true;
}

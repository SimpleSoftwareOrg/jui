#ifndef JUI_LINUX_APP_SCRIPT_TEXT_H
#define JUI_LINUX_APP_SCRIPT_TEXT_H

#include <stdbool.h>
#include <stdint.h>

struct script_text {
    const char *bytes;
    uint32_t length;
    uint32_t offset;
    uint32_t line;
};

struct script_line {
    const char *start;
    uint32_t length;
};

bool script_text_open(struct script_text *text, const char *path);
bool script_text_next(struct script_text *text, struct script_line *line);

#endif

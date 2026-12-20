#ifndef JUI_CORE_FRAME_MARKS_H
#define JUI_CORE_FRAME_MARKS_H

#include <stdint.h>

enum {
    jui_mark_bits = 32,
    jui_mark_words = 16,
    jui_name_cap = 16,
    jui_check_note_cap = 32
};

enum {
    jui_severity_error = 0,
    jui_severity_warning = 1,
    jui_severity_info = 2
};

typedef struct {
    uint32_t node;
    uint32_t source;
    uint32_t slot;
} JuiNameFrom;

typedef struct {
    uint32_t node;
    uint32_t severity;
    uint32_t offset;
    uint32_t length;
} JuiCheckNote;

typedef struct {
    uint32_t disabled[jui_mark_words];
    JuiNameFrom names[jui_name_cap];
    uint32_t name_count;
    JuiCheckNote checks[jui_check_note_cap];
    uint32_t check_count;
} JuiMarks;

#endif

#ifndef JUI_PROTOCOL_JSON_TESTS_EVENTS_H
#define JUI_PROTOCOL_JSON_TESTS_EVENTS_H

#include <stdint.h>

#include "protocol/json/json.h"

enum { events_log_bytes = 65536 };

typedef struct {
    uint8_t bytes[events_log_bytes];
    uint32_t used;
    uint32_t count;
    uint32_t errors;
} EventLog;

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} EventInput;

void events_run(const EventInput *source, uint32_t split, uint32_t piece, EventLog *log);
void events_text(const char *input, EventLog *log);
bool events_same(const EventLog *left, const EventLog *right);

#endif

#include <string.h>

#include "events.h"

static JsonTokenizer tokenizer;

static void log_bytes(EventLog *log, const void *bytes, uint32_t length) {
    if (length > events_log_bytes - log->used) {
        log->used = events_log_bytes;
        return;
    }
    if (length > 0) {
        memcpy(log->bytes + log->used, bytes, length);
    }
    log->used += length;
}

static void log_event(EventLog *log, const JsonEvent *event) {
    uint8_t head[3] = {(uint8_t)('@' + event->kind), (uint8_t)('0' + event->error), ':'};
    log_bytes(log, head, 3);
    log_bytes(log, event->text, event->text == NULL ? 0 : event->length);
    log_bytes(log, "|", 1);
    log->count++;
    log->errors += event->kind == json_event_error ? 1 : 0;
}

static void feed(const uint8_t *chunk, uint32_t length, EventLog *log) {
    uint32_t offset = 0;
    JsonEvent event;
    do {
        offset += json_next(&tokenizer, chunk + offset, length - offset, &event);
        if (event.kind != json_event_none) {
            log_event(log, &event);
        }
    } while (event.kind != json_event_none || offset < length);
}

void events_run(const EventInput *source, uint32_t split, uint32_t piece, EventLog *log) {
    const uint8_t *input = source->bytes;
    uint32_t length = source->length;
    memset(log, 0, sizeof *log);
    json_open(&tokenizer);
    feed(input, split, log);
    for (uint32_t offset = split; offset < length;) {
        uint32_t size = piece == 0 || piece > length - offset ? length - offset : piece;
        feed(input + offset, size, log);
        offset += size;
    }
    json_end_of_input(&tokenizer);
    JsonEvent event;
    do {
        (void)json_next(&tokenizer, NULL, 0, &event);
        if (event.kind != json_event_none) {
            log_event(log, &event);
        }
    } while (event.kind != json_event_none);
}

void events_text(const char *input, EventLog *log) {
    EventInput source = {(const uint8_t *)input, (uint32_t)strlen(input)};
    events_run(&source, 0, 0, log);
}

bool events_same(const EventLog *left, const EventLog *right) {
    return left->used == right->used && left->count == right->count && memcmp(left->bytes, right->bytes, left->used) == 0;
}

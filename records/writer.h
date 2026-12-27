#ifndef JUI_RECORDS_WRITER_H
#define JUI_RECORDS_WRITER_H

#include "records/records.h"

typedef struct {
    uint8_t *buffer;
    uint32_t capacity;
    uint32_t used;
    uint32_t start;
    uint32_t sequence;
    bool open;
    bool failed;
} RecordsWriter;

void records_writer_open(RecordsWriter *writer, uint8_t *buffer, uint32_t capacity, uint32_t first_sequence);
void *records_writer_start(RecordsWriter *writer, uint32_t kind, uint32_t cause);
RecordsSpan records_writer_tail(RecordsWriter *writer, const void *bytes, uint32_t length);
uint32_t records_writer_finish(RecordsWriter *writer);

#endif

#ifndef JUI_RECORDS_RING_RING_H
#define JUI_RECORDS_RING_RING_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

enum { records_ring_line_bytes = 64 };

typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
    _Alignas(records_ring_line_bytes) _Atomic uint32_t head;
    _Alignas(records_ring_line_bytes) _Atomic uint32_t tail;
    uint32_t dropped;
} RecordsRing;

__attribute__((warn_unused_result)) bool records_ring_init(RecordsRing *ring, uint8_t *storage, uint32_t capacity);
__attribute__((warn_unused_result)) bool records_ring_write(RecordsRing *ring, const uint8_t *batch, uint32_t length);
__attribute__((warn_unused_result)) uint32_t records_ring_writable(const RecordsRing *ring);
__attribute__((warn_unused_result)) uint32_t records_ring_readable(const RecordsRing *ring);
__attribute__((warn_unused_result)) uint32_t records_ring_read(RecordsRing *ring, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t records_ring_read_bytes(RecordsRing *ring, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) const uint8_t *records_ring_peek(const RecordsRing *ring, uint32_t *length);
void records_ring_consume(RecordsRing *ring, uint32_t length);

#endif

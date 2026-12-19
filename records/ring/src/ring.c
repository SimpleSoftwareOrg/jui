#include "records/ring/ring.h"

#include <stddef.h>
#include <string.h>

#include "records/records.h"

enum { ring_capacity_limit = 1 << 30 };

bool records_ring_init(RecordsRing *ring, uint8_t *storage, uint32_t capacity) {
    bool power = capacity >= records_align && capacity <= ring_capacity_limit && (capacity & (capacity - 1)) == 0;
    ring->bytes = storage;
    ring->capacity = power && storage != NULL ? capacity : 0;
    ring->dropped = 0;
    atomic_init(&ring->head, 0);
    atomic_init(&ring->tail, 0);
    return ring->capacity != 0;
}

static void copy_in(RecordsRing *ring, uint32_t position, const uint8_t *batch, uint32_t length) {
    uint32_t start = position & (ring->capacity - 1);
    uint32_t first = ring->capacity - start < length ? ring->capacity - start : length;
    memcpy(ring->bytes + start, batch, first);
    memcpy(ring->bytes, batch + first, length - first);
}

static void copy_out(const RecordsRing *ring, uint32_t position, uint8_t *out, uint32_t length) {
    uint32_t start = position & (ring->capacity - 1);
    uint32_t first = ring->capacity - start < length ? ring->capacity - start : length;
    memcpy(out, ring->bytes + start, first);
    memcpy(out + first, ring->bytes, length - first);
}

uint32_t records_ring_writable(const RecordsRing *ring) {
    uint32_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    return ring->capacity - (head - tail);
}

bool records_ring_write(RecordsRing *ring, const uint8_t *batch, uint32_t length) {
    if (length == 0 || length > records_ring_writable(ring)) {
        return length == 0;
    }
    uint32_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    copy_in(ring, head, batch, length);
    atomic_store_explicit(&ring->head, head + length, memory_order_release);
    return true;
}

uint32_t records_ring_readable(const RecordsRing *ring) {
    uint32_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    return head - tail;
}

static uint32_t take(RecordsRing *ring, uint8_t *out, uint32_t capacity, uint32_t *available) {
    *available = records_ring_readable(ring);
    uint32_t length = *available < capacity ? *available : capacity;
    copy_out(ring, atomic_load_explicit(&ring->tail, memory_order_relaxed), out, length);
    return length;
}

static void release(RecordsRing *ring, uint32_t length) {
    uint32_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    atomic_store_explicit(&ring->tail, tail + length, memory_order_release);
}

uint32_t records_ring_read_bytes(RecordsRing *ring, uint8_t *out, uint32_t capacity) {
    uint32_t available = 0;
    uint32_t length = take(ring, out, capacity, &available);
    release(ring, length);
    return length;
}

static uint32_t whole_records(const uint8_t *bytes, uint32_t length) {
    uint32_t place = 0;
    uint32_t size = records_check(bytes, length);
    while (size > 0) {
        place += size;
        size = records_check(bytes + place, length - place);
    }
    return place;
}

uint32_t records_ring_read(RecordsRing *ring, uint8_t *out, uint32_t capacity) {
    uint32_t available = 0;
    uint32_t length = take(ring, out, capacity, &available);
    uint32_t whole = whole_records(out, length);
    bool broken = whole == 0 && length > 0 && length == available;
    ring->dropped += broken ? length : 0;
    release(ring, broken ? length : whole);
    return whole;
}

static uint32_t contiguous(const RecordsRing *ring, uint32_t *start) {
    uint32_t available = records_ring_readable(ring);
    *start = atomic_load_explicit(&ring->tail, memory_order_relaxed) & (ring->capacity - 1);
    uint32_t room = ring->capacity - *start;
    return available < room ? available : room;
}

const uint8_t *records_ring_peek(const RecordsRing *ring, uint32_t *length) {
    uint32_t start = 0;
    uint32_t run = contiguous(ring, &start);
    *length = run == 0 ? 0 : whole_records(ring->bytes + start, run);
    return *length == 0 ? NULL : ring->bytes + start;
}

void records_ring_consume(RecordsRing *ring, uint32_t length) {
    uint32_t available = records_ring_readable(ring);
    release(ring, length < available ? length : available);
}

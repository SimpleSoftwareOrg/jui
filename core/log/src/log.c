#include "core/log/log.h"
#include "rt/conv.h"

#include <stdbool.h>
#include <string.h>

enum {
    log_ellipsis_bytes = 3,
    log_space = 32,
    log_delete = 127,
    log_follower_mask = 192,
    log_follower = 128,
    log_wrapped = 0,
    log_covered = 1,
    log_reasons = 3
};

_Static_assert(jui_log_cap > 0 && jui_log_line_cap > 0, "log caps");
_Static_assert(jui_log_line_bytes > log_ellipsis_bytes && jui_log_line_bytes <= jui_log_text_bytes, "log line bytes");

static const uint8_t log_ellipsis[log_ellipsis_bytes] = {0xe2, 0x80, 0xa6};

__attribute__((noinline)) static void ring_reset(JuiLog *ring, uint32_t surface, uint32_t component) {
    ring->surface = surface;
    ring->component = component;
    ring->first = 0;
    ring->count = 0;
    ring->dropped = 0;
    ring->head = 0;
    ring->appended = 0;
    ring->evicted = 0;
}

static void forget(JuiLogs *logs, uint32_t surface, bool every) {
    for (uint32_t i = 0; i < jui_log_cap; i++) {
        if (every || logs->logs[i].surface == surface) {
            ring_reset(&logs->logs[i], RECORDS_NONE, RECORDS_NONE);
        }
    }
}

void jui_log_init(JuiLogs *logs) {
    forget(logs, RECORDS_NONE, true);
}

void jui_log_forget(JuiLogs *logs, uint32_t surface) {
    forget(logs, surface, false);
}

static bool owned(const JuiLog *ring, uint32_t surface, uint32_t component) {
    return ring->surface == surface && ring->component == component;
}

const JuiLog *jui_log_find(const JuiLogs *logs, uint32_t surface, uint32_t component) {
    for (uint32_t i = 0; i < jui_log_cap; i++) {
        const JuiLog *ring = &logs->logs[i];
        if (surface != RECORDS_NONE && owned(ring, surface, component)) {
            return ring;
        }
    }
    return 0;
}

static JuiLog *ring_take(JuiLogs *logs, uint32_t surface, uint32_t component, bool clear) {
    JuiLog *found = 0;
    JuiLog *vacant = 0;
    for (uint32_t i = 0; i < jui_log_cap && found == 0; i++) {
        JuiLog *ring = &logs->logs[i];
        found = owned(ring, surface, component) ? ring : 0;
        vacant = vacant == 0 && ring->surface == RECORDS_NONE ? ring : vacant;
    }
    JuiLog *taken = found != 0 ? found : vacant;
    if (taken != 0 && (found == 0 || clear)) {
        ring_reset(taken, surface, component);
    }
    return taken;
}

static uint32_t line_length(JuiBytes span, uint32_t start) {
    const uint8_t *line = span.bytes + start;
    const uint8_t *end = memchr(line, 0, span.length - start);
    return end != 0 ? conv_at_most_u32((size_t)(end - line)) : span.length - start;
}

static bool record_valid(const RecordsLogAppend *record, JuiBytes span) {
    bool closed = span.length == 0 || span.bytes[span.length - 1] == 0;
    uint32_t ends = 0;
    for (uint32_t start = 0; closed && start < span.length; start += line_length(span, start) + 1) {
        ends++;
    }
    return record->surface != RECORDS_NONE && closed && ends == record->count;
}

static void evict(JuiLog *ring) {
    ring->first = (ring->first + 1) % jui_log_line_cap;
    ring->count--;
    ring->dropped += ring->dropped < UINT32_MAX ? 1 : 0;
    ring->evicted += ring->evicted < UINT32_MAX ? 1 : 0;
}

static uint32_t oldest_start(const JuiLog *ring) {
    return ring->lines[ring->first].start;
}

static bool in_the_way(const JuiLog *ring, uint32_t reason, uint32_t place, uint32_t room) {
    uint32_t start = oldest_start(ring);
    if (reason == log_wrapped) {
        return place == 0 && ring->head != 0 && start >= ring->head;
    }
    return reason == log_covered ? start >= place && start < place + room : ring->count >= jui_log_line_cap;
}

static uint32_t make_room(JuiLog *ring, uint32_t room) {
    uint32_t place = ring->head + room <= jui_log_text_bytes ? ring->head : 0;
    for (uint32_t reason = 0; reason < log_reasons; reason++) {
        while (ring->count > 0 && in_the_way(ring, reason, place, room)) {
            evict(ring);
        }
    }
    return place;
}

static uint32_t cut_length(const uint8_t *bytes, uint32_t length) {
    if (length <= jui_log_line_bytes) {
        return length;
    }
    uint32_t kept = jui_log_line_bytes - log_ellipsis_bytes;
    while (kept > 0 && (bytes[kept] & log_follower_mask) == log_follower) {
        kept--;
    }
    return kept;
}

static void copy_clean(uint8_t *out, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        out[i] = bytes[i] < log_space || bytes[i] == log_delete ? log_space : bytes[i];
    }
}

static void store(JuiLog *ring, const uint8_t *bytes, uint32_t length) {
    uint32_t kept = cut_length(bytes, length);
    uint32_t total = kept < length ? kept + log_ellipsis_bytes : length;
    uint32_t room = total > 0 ? total : 1;
    uint32_t place = make_room(ring, room);
    copy_clean(ring->text + place, bytes, kept);
    if (kept < length) {
        memcpy(ring->text + place + kept, log_ellipsis, log_ellipsis_bytes);
    }
    JuiLogLine *entry = &ring->lines[(ring->first + ring->count) % jui_log_line_cap];
    entry->start = place;
    entry->length = total;
    ring->count++;
    ring->head = place + room;
    ring->appended += ring->appended < UINT32_MAX ? 1 : 0;
}

static void store_all(JuiLog *ring, JuiBytes span) {
    uint32_t length = 0;
    for (uint32_t start = 0; start < span.length; start += length + 1) {
        length = line_length(span, start);
        store(ring, span.bytes + start, length);
    }
}

static uint32_t saturated(uint32_t value, uint32_t more) {
    return value > UINT32_MAX - more ? UINT32_MAX : value + more;
}

JuiLogStatus jui_log_append(JuiLogs *logs, const RecordsLogAppend *record) {
    JuiBytes span = {records_span_bytes(&record->header, record->lines), record->lines.length};
    if (!record_valid(record, span)) {
        return jui_log_malformed;
    }
    JuiLog *ring = ring_take(logs, record->surface, record->component, (record->flags & records_log_clear) != 0);
    if (ring == 0) {
        return jui_log_full;
    }
    ring->dropped = saturated(ring->dropped, record->dropped);
    store_all(ring, span);
    return jui_log_ok;
}

JuiBytes jui_log_line(const JuiLog *ring, uint32_t index) {
    JuiBytes line = {0, 0};
    if (ring == 0 || index >= ring->count) {
        return line;
    }
    const JuiLogLine *entry = &ring->lines[(ring->first + index) % jui_log_line_cap];
    line.bytes = ring->text + entry->start;
    line.length = entry->length;
    return line;
}

JuiLogCounts jui_log_counts(const JuiLog *ring) {
    JuiLogCounts counts = {0, 0, 0, 0};
    if (ring == 0) {
        return counts;
    }
    counts.kept = ring->count;
    counts.appended = ring->appended;
    counts.evicted = ring->evicted;
    for (uint32_t i = 0; i < ring->count; i++) {
        uint32_t length = ring->lines[(ring->first + i) % jui_log_line_cap].length;
        counts.used_bytes += length > 0 ? length : 1;
    }
    return counts;
}

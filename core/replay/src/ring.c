#include <string.h>

#include "core/replay/replay.h"

static uint32_t padded(uint32_t length) {
    return length + (jui_replay_entry_bytes - length % jui_replay_entry_bytes) % jui_replay_entry_bytes;
}

static void put(JuiReplay *replay, uint32_t position, const void *bytes, uint32_t length) {
    uint32_t offset = position % jui_replay_ring_bytes;
    uint32_t first = length < jui_replay_ring_bytes - offset ? length : jui_replay_ring_bytes - offset;
    const uint8_t *source = bytes;
    memcpy(replay->ring + offset, source, first);
    memcpy(replay->ring, source + first, length - first);
}

static void get(const JuiReplay *replay, uint32_t position, void *bytes, uint32_t length) {
    uint32_t offset = position % jui_replay_ring_bytes;
    uint32_t first = length < jui_replay_ring_bytes - offset ? length : jui_replay_ring_bytes - offset;
    uint8_t *target = bytes;
    memcpy(target, replay->ring + offset, first);
    memcpy(target + first, replay->ring, length - first);
}

static uint32_t entry_size(const JuiReplay *replay, uint32_t position) {
    uint32_t head[2] = {0, 0};
    get(replay, position, head, sizeof head);
    return jui_replay_entry_bytes + padded(head[1]);
}

static void drop_oldest(JuiReplay *replay) {
    uint32_t size = entry_size(replay, replay->start);
    replay->start = (replay->start + size) % jui_replay_ring_bytes;
    replay->used -= size;
    replay->header.entries--;
    replay->header.dropped++;
}

bool jui_replay_open(JuiReplay *replay, uint32_t kind, uint32_t length) {
    uint32_t size = jui_replay_entry_bytes + padded(length);
    if (size > jui_replay_ring_bytes) {
        return false;
    }
    while (jui_replay_ring_bytes - replay->used < size) {
        drop_oldest(replay);
    }
    static const uint8_t zeros[jui_replay_entry_bytes] = {0};
    uint32_t head[2] = {kind, length};
    uint32_t position = replay->start + replay->used;
    put(replay, position, head, sizeof head);
    put(replay, position + jui_replay_entry_bytes + length, zeros, padded(length) - length);
    replay->cursor = position + jui_replay_entry_bytes;
    replay->used += size;
    replay->since_snapshot += size;
    replay->header.entries++;
    return true;
}

void jui_replay_put(JuiReplay *replay, const void *bytes, uint32_t length) {
    if (length == 0) {
        return;
    }
    put(replay, replay->cursor, bytes, length);
    replay->cursor += length;
}

static bool append(JuiReplay *replay, uint32_t kind, const void *bytes, uint32_t length) {
    if (!jui_replay_open(replay, kind, length)) {
        return false;
    }
    jui_replay_put(replay, bytes, length);
    return true;
}

void jui_replay_init(JuiReplay *replay, uint64_t build) {
    memset(&replay->header, 0, sizeof replay->header);
    replay->header.magic = jui_replay_magic;
    replay->header.format = jui_replay_format;
    replay->header.build = build;
    replay->start = 0;
    replay->used = 0;
    memset(&replay->pending, 0, sizeof replay->pending);
    replay->boundaries = 0;
    replay->cursor = 0;
    replay->actions_seen = 0;
    replay->since_snapshot = 0;
    replay->snapshot_bytes = 0;
    replay->lost = false;
    replay->secret = false;
}

void jui_replay_restart(JuiReplay *replay) {
    if (replay->header.entries == 0) {
        return;
    }
    replay->header.dropped += replay->header.entries;
    replay->header.entries = 0;
    replay->start = 0;
    replay->used = 0;
    replay->since_snapshot = jui_replay_ring_bytes;
    replay->snapshot_bytes = 0;
}

void jui_replay_set_catalog(JuiReplay *replay, uint32_t slot, uint64_t hash) {
    if (slot < records_cap_catalog) {
        replay->header.catalogs[slot] = hash;
    }
}

void jui_replay_set_font(JuiReplay *replay, uint32_t slot, uint64_t hash) {
    if (slot < jui_replay_font_cap) {
        replay->header.fonts[slot] = hash;
    }
}

bool jui_replay_note_input(JuiReplay *replay, JuiBytes record) {
    return append(replay, jui_replay_input, record.bytes, record.length);
}

void jui_replay_unveil(JuiReplay *replay, JuiBytes record) {
    put(replay, replay->cursor - record.length, record.bytes, record.length);
}

bool jui_replay_note_message(JuiReplay *replay, const JuiReplayMessage *message) {
    return append(replay, jui_replay_message, message, sizeof *message);
}

bool jui_replay_note_frame(JuiReplay *replay, const JuiReplayFrame *frame) {
    return append(replay, jui_replay_frame, frame, sizeof *frame);
}

bool jui_replay_note_packages(JuiReplay *replay, uint32_t bound) {
    JuiReplayPackages packages = {bound, 0};
    return append(replay, jui_replay_package, &packages, sizeof packages);
}

uint32_t jui_replay_export(const JuiReplay *replay, uint8_t *out, uint32_t capacity) {
    uint32_t total = sizeof replay->header + replay->used;
    if (capacity < total) {
        return 0;
    }
    memcpy(out, &replay->header, sizeof replay->header);
    get(replay, replay->start, out + sizeof replay->header, replay->used);
    return total;
}

uint32_t jui_replay_size(const JuiReplay *replay) {
    return sizeof replay->header + replay->used;
}

uint32_t jui_replay_slice(const JuiReplay *replay, uint32_t offset, uint8_t *out, uint32_t capacity) {
    uint32_t total = jui_replay_size(replay);
    uint32_t head = sizeof replay->header;
    uint32_t count = offset < total ? total - offset : 0;
    count = count < capacity ? count : capacity;
    uint32_t from_header = offset < head ? head - offset : 0;
    from_header = from_header < count ? from_header : count;
    const uint8_t *header = (const void *)&replay->header;
    if (from_header > 0) {
        memcpy(out, header + offset, from_header);
    }
    uint32_t skip = offset > head ? offset - head : 0;
    get(replay, replay->start + skip, out + from_header, count - from_header);
    return count;
}

bool jui_replay_header(JuiBytes log, JuiReplayHeader *header) {
    if (log.length < sizeof *header) {
        return false;
    }
    memcpy(header, log.bytes, sizeof *header);
    return header->magic == jui_replay_magic && header->format == jui_replay_format;
}

bool jui_replay_fonts_late(const JuiReplayHeader *header) {
    for (uint32_t slot = 0; slot < jui_replay_font_first; slot++) {
        if (header->fonts[slot] == 0) {
            return true;
        }
    }
    return false;
}

bool jui_replay_next(JuiBytes log, uint32_t *offset, JuiReplayEntry *entry) {
    uint32_t position = *offset < sizeof(JuiReplayHeader) ? sizeof(JuiReplayHeader) : *offset;
    if (position > log.length || log.length - position < jui_replay_entry_bytes) {
        return false;
    }
    uint32_t head[2] = {0, 0};
    memcpy(head, log.bytes + position, sizeof head);
    uint32_t room = log.length - position - jui_replay_entry_bytes;
    if (head[1] > room || padded(head[1]) > room) {
        return false;
    }
    entry->kind = head[0];
    entry->bytes.bytes = log.bytes + position + jui_replay_entry_bytes;
    entry->bytes.length = head[1];
    *offset = position + jui_replay_entry_bytes + padded(head[1]);
    return true;
}

#include <string.h>

#include "core/replay/replay.h"

enum { veil_row_bits = 4, veil_follows = 0xa0 };

static const uint8_t stand_ins[] = {0, 0, 'x', 'x', 'x', 'x', 'x', 'x', veil_follows, veil_follows, veil_follows, veil_follows, 0xc3, 0xd3, 0xe3, 0xf3};

static uint8_t stand_in(uint8_t byte) {
    uint8_t other = stand_ins[byte >> veil_row_bits];
    return other != 0 ? other : byte;
}

void jui_replay_put_veiled(JuiReplay *replay, const void *bytes, uint32_t length) {
    const uint8_t *letters = bytes;
    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = stand_in(letters[i]);
        jui_replay_put(replay, &byte, sizeof byte);
    }
}

static bool veil_text(JuiReplay *replay, JuiBytes record) {
    if (record.length <= sizeof(RecordsText)) {
        return false;
    }
    bool noted = jui_replay_open(replay, jui_replay_input, record.length);
    if (noted) {
        jui_replay_put(replay, record.bytes, sizeof(RecordsText));
        jui_replay_put_veiled(replay, record.bytes + sizeof(RecordsText), record.length - sizeof(RecordsText));
    }
    return noted;
}

static bool commands(uint32_t modifiers) {
    return (modifiers & (records_modifier_control | records_modifier_meta)) != 0 && (modifiers & records_modifier_alt) == 0;
}

static bool veil_key(JuiReplay *replay, JuiBytes record) {
    RecordsKey key;
    if (record.length != sizeof key) {
        return false;
    }
    memcpy(&key, record.bytes, sizeof key);
    if (key.code >= records_key_named_base || commands(key.modifiers)) {
        return false;
    }
    key.code = 'x';
    key.modifiers &= ~(uint32_t)records_modifier_shift;
    return jui_replay_note_input(replay, (JuiBytes){(const void *)&key, sizeof key});
}

bool jui_replay_note_veiled(JuiReplay *replay, JuiBytes record) {
    if (record.length < records_header_bytes) {
        return false;
    }
    RecordsHeader header;
    memcpy(&header, record.bytes, sizeof header);
    if (header.kind == records_kind_text) {
        return veil_text(replay, record);
    }
    return header.kind == records_kind_key && veil_key(replay, record);
}

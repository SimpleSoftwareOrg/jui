#include <string.h>

#include "core/replay/replay.h"

enum { veil_row_bits = 4, veil_follows = 0xa0 };

static const uint8_t stand_ins[] = {0, 0, 'x', 'x', 'x', 'x', 'x', 'x', veil_follows, veil_follows, veil_follows, veil_follows, 0xc3, 0xd3, 0xe3, 0xf3};

static uint8_t stand_in(uint8_t byte) {
    uint8_t other = stand_ins[byte >> veil_row_bits];
    return other != 0 ? other : byte;
}

static bool veil_text(JuiReplay *replay, JuiBytes record) {
    if (record.length <= sizeof(RecordsText)) {
        return false;
    }
    bool noted = jui_replay_open(replay, jui_replay_input, record.length);
    jui_replay_put(replay, record.bytes, noted ? sizeof(RecordsText) : 0);
    for (uint32_t i = sizeof(RecordsText); noted && i < record.length; i++) {
        uint8_t byte = stand_in(record.bytes[i]);
        jui_replay_put(replay, &byte, sizeof byte);
    }
    return noted;
}

static bool writes(const RecordsKey *key) {
    uint32_t commands = records_modifier_control | records_modifier_meta;
    bool command = (key->modifiers & commands) != 0 && (key->modifiers & records_modifier_alt) == 0;
    return key->code < records_key_named_base && !command;
}

static bool veil_key(JuiReplay *replay, JuiBytes record) {
    RecordsKey key;
    if (record.length != sizeof key) {
        return false;
    }
    memcpy(&key, record.bytes, sizeof key);
    if (!writes(&key)) {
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

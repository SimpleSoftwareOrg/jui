#include "internal.h"

#include <string.h>

enum {
    word_bytes = sizeof(uint32_t),
    head_words = 2,
    most_words = head_words + jui_kept_words,
    length_bits = 8,
    length_mask = 255,
    sum_shift = 24
};

static const uint32_t every_length = 0x01010101;

_Static_assert(jui_kept_cap == word_bytes, "one word holds the length of every place");
_Static_assert(jui_kept_cap * most_words <= length_mask, "the lengths of all places add up in eight bits");

uint32_t snapshot_kept_size(uint32_t lengths) {
    return (lengths * every_length >> sum_shift) * word_bytes;
}

bool snapshot_kept_fits(uint32_t lengths) {
    bool fits = true;
    for (uint32_t left = lengths; left != 0; left >>= length_bits) {
        uint32_t length = left & length_mask;
        fits = fits && length <= most_words && (length == 0 || length >= head_words);
    }
    return fits;
}

uint32_t snapshot_kept(Sink *sink, const JuiEngine *engine) {
    uint32_t lengths = 0;
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        const JuiKept *kept = &engine->tables.kept[i];
        uint32_t slot = jui_component_slot_id(&engine->tables, kept->owner);
        uint32_t count = 0;
        for (uint32_t word = 0; word < jui_kept_words; word++) {
            count = kept->words[word] != 0 ? word + 1 : count;
        }
        if (slot != jui_row_none) {
            lengths |= (count + head_words) << i * length_bits;
            if (sink != 0) {
                jui_replay_put(sink->replay, &slot, sizeof slot);
                jui_replay_put(sink->replay, &kept->item, sizeof kept->item);
                jui_replay_put(sink->replay, kept->words, count * word_bytes);
            }
        }
    }
    return lengths;
}

void snapshot_kept_restore(JuiEngine *engine, uint32_t lengths, const uint8_t *bytes) {
    const uint8_t *next = bytes;
    memset(engine->tables.kept, UINT8_MAX, sizeof engine->tables.kept);
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        uint32_t length = lengths >> i * length_bits & length_mask;
        if (length > 0) {
            JuiKept *kept = &engine->tables.kept[i];
            uint32_t slot = 0;
            memcpy(&slot, next, sizeof slot);
            memset(kept->words, 0, sizeof kept->words);
            memcpy(&kept->item, next + sizeof slot, sizeof kept->item);
            memcpy(kept->words, next + head_words * word_bytes, (length - head_words) * word_bytes);
            kept->owner = jui_component_row(&engine->tables, slot);
        }
        next += length * word_bytes;
    }
}

void snapshot_rows_restore(JuiEngine *engine, uint32_t rows, const uint8_t *bytes) {
    for (uint32_t i = 0; i < rows; i++) {
        JuiSnapshotRow kept;
        memcpy(&kept, bytes + i * sizeof kept, sizeof kept);
        uint32_t row = jui_component_row(&engine->tables, kept.slot);
        if (row != jui_row_none) {
            jui_component_set_state(&engine->tables, row, kept.state);
        }
    }
}

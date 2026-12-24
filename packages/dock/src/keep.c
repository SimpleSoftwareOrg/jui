#include "layout.h"

enum {
    entry_bits = 10,
    entry_mask = 1023,
    entries_in_word = 3,
    entries_most = dock_kept_words * entries_in_word,
    print_most = 511,
    salt_bits = 2,
    salt_mask = 3,
    salt_shift = 30,
    salts = 1 << salt_bits * dock_kept_words
};

static const uint32_t spread = 2654435761u;
static const uint32_t high_half = 16;

static uint32_t print_of(uint32_t key, uint32_t salt) {
    return ((key ^ salt) * spread >> high_half) % print_most + 1;
}

static uint32_t entry_at(const DockKept *kept, uint32_t index) {
    return kept->words[index / entries_in_word] >> index % entries_in_word * entry_bits & entry_mask;
}

static uint32_t salt_of(const DockKept *kept) {
    uint32_t salt = 0;
    for (uint32_t i = 0; i < dock_kept_words; i++) {
        salt |= kept->words[i] >> salt_shift << i * salt_bits;
    }
    return salt;
}

static bool tells_apart(const DockLayout *layout, uint32_t salt) {
    for (uint32_t i = 0; i < layout->known; i++) {
        for (uint32_t j = 0; j < i; j++) {
            uint32_t first = layout->keys[i];
            uint32_t second = layout->keys[j];
            if (first != second && print_of(first, salt) == print_of(second, salt)) {
                return false;
            }
        }
    }
    return true;
}

static uint32_t fitting_salt(const DockLayout *layout) {
    uint32_t salt = 0;
    while (salt < salts - 1 && !tells_apart(layout, salt)) {
        salt++;
    }
    return salt;
}

static uint32_t entry_with(const DockKept *kept, uint32_t print, uint32_t used) {
    uint32_t index = 0;
    while (index < entries_most && (entry_at(kept, index) >> 1 != print || (used >> index & 1) != 0)) {
        index++;
    }
    return index;
}

uint32_t dock_recall(const DockLayout *layout, const DockKept *kept) {
    uint32_t salt = salt_of(kept);
    uint32_t used = 0;
    uint32_t state = 0;
    for (uint32_t tab = 0; tab < layout->known; tab++) {
        uint32_t index = entry_with(kept, print_of(layout->keys[tab], salt), used);
        if (index < entries_most) {
            used |= 1u << index;
            state |= ((entry_at(kept, index) & 1) | 1u << dock_known_most) << tab;
        }
    }
    return state;
}

DockKept dock_keep(const DockLayout *layout, uint32_t state) {
    DockKept kept = {{0}};
    uint32_t salt = fitting_salt(layout);
    uint32_t count = 0;
    for (uint32_t i = 0; i < layout->known * dock_halves && count < entries_most; i++) {
        uint32_t tab = i % layout->known;
        uint32_t chosen = state >> tab & 1;
        bool held = (state >> dock_known_most >> tab & 1) != 0;
        if (i < layout->known ? chosen != 0 : held && chosen == 0) {
            kept.words[count / entries_in_word] |= (print_of(layout->keys[tab], salt) << 1 | chosen) << count % entries_in_word * entry_bits;
            count++;
        }
    }
    for (uint32_t i = 0; i < dock_kept_words && count > 0; i++) {
        kept.words[i] |= (salt >> i * salt_bits & salt_mask) << salt_shift;
    }
    return kept;
}

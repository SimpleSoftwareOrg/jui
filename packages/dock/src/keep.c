#include "layout.h"

enum {
    word_bits = 32,
    header_field_bits = 4,
    header_bits = 2 * header_field_bits,
    payload_bits = dock_kept_words * word_bits - header_bits,
    salts = 1 << header_field_bits,
    marks = 3,
    first_fold = 15,
    second_fold = 13,
    all_tabs = dock_half_mask
};

static const uint32_t spread = 2654435761u;
static const uint32_t scatter = 2246822519u;
static const uint8_t print_bits[dock_groups_most + 1] = {0, 31, 31, 31, 24, 20, 19, 17, 15};

static uint32_t mixed(uint32_t key, uint32_t salt) {
    uint32_t mix = key ^ salt * spread;
    mix = (mix ^ mix >> first_fold) * scatter;
    return mix ^ mix >> second_fold;
}

static uint32_t taken(const DockKept *kept, uint32_t place, uint32_t bits) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < bits; i++) {
        value |= (kept->words[(place + i) / word_bits] >> (place + i) % word_bits & 1) << i;
    }
    return value;
}

static void put(DockKept *kept, uint32_t place, uint32_t bits, uint32_t value) {
    for (uint32_t i = 0; i < bits; i++) {
        kept->words[(place + i) / word_bits] |= (value >> i & 1) << (place + i) % word_bits;
    }
}

static uint32_t salt_of(const DockKept *kept) {
    return taken(kept, 0, header_field_bits);
}

static uint32_t opened_of(const DockKept *kept) {
    return dock_less(taken(kept, header_field_bits, header_field_bits), dock_groups_most);
}

static uint32_t place_of_mark(const DockKept *kept, uint32_t key, uint32_t mark) {
    uint32_t opened = opened_of(kept);
    uint32_t used = opened * print_bits[opened];
    return header_bits + used + mixed(key, salt_of(kept) + (mark + 1) * salts) % (payload_bits - used);
}

static bool is_held(const DockKept *kept, uint32_t key) {
    bool held = true;
    for (uint32_t i = 0; i < marks && opened_of(kept) < dock_groups_most; i++) {
        held = held && taken(kept, place_of_mark(kept, key, i), 1) != 0;
    }
    return held;
}

static uint32_t print_of(const DockKept *kept, uint32_t key) {
    return mixed(key, salt_of(kept)) >> (word_bits - print_bits[opened_of(kept)]);
}

static bool is_opened(const DockKept *kept, uint32_t key) {
    uint32_t opened = opened_of(kept);
    for (uint32_t i = 0; i < opened; i++) {
        if (taken(kept, header_bits + i * print_bits[opened], print_bits[opened]) == print_of(kept, key)) {
            return true;
        }
    }
    return false;
}

static bool stands_twice(const DockLayout *layout, uint32_t tab) {
    for (uint32_t i = 0; i < tab; i++) {
        if (layout->keys[i] == layout->keys[tab]) {
            return true;
        }
    }
    return false;
}

static uint32_t recalled(const DockLayout *layout, const DockKept *kept, uint32_t tabs) {
    uint32_t state = 0;
    for (uint32_t tab = 0; tab < layout->known; tab++) {
        if ((tabs >> tab & 1) != 0 && !stands_twice(layout, tab)) {
            uint32_t opened = is_opened(kept, layout->keys[tab]) ? 1 : 0;
            uint32_t held = opened != 0 || is_held(kept, layout->keys[tab]) ? 1 : 0;
            state |= (opened | held << dock_known_most) << tab;
        }
    }
    return state;
}

uint32_t dock_recall(const DockLayout *layout, const DockKept *kept) {
    uint32_t tabs = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        tabs |= layout->panels[i].tab != dock_nothing ? 1u << layout->panels[i].tab : 0;
    }
    return recalled(layout, kept, tabs);
}

typedef struct {
    uint32_t tabs;
    uint32_t count;
} Opened;

static Opened first_opened(const DockLayout *layout, uint32_t state, uint32_t most) {
    Opened opened = {0, 0};
    for (uint32_t i = 0; i < layout->panel_count * dock_halves; i++) {
        uint32_t index = i % layout->panel_count;
        const DockPanel *panel = &layout->panels[index];
        bool shows = layout->nodes[panel->group].open == index;
        bool chosen = panel->tab != dock_nothing && (state >> panel->tab & 1) != 0;
        if (chosen && shows == (i < layout->panel_count) && opened.count < most) {
            opened.tabs |= 1u << panel->tab;
            opened.count++;
        }
    }
    return opened;
}

static DockKept written(const DockLayout *layout, const Opened *opened, uint32_t held, uint32_t salt) {
    DockKept kept = {{0}};
    uint32_t place = header_bits;
    put(&kept, 0, header_field_bits, (opened->tabs | held) != 0 ? salt : 0);
    put(&kept, header_field_bits, header_field_bits, opened->count);
    uint32_t others = opened->count < dock_groups_most ? held & ~opened->tabs : 0;
    for (uint32_t tab = 0; tab < layout->known; tab++) {
        uint32_t key = layout->keys[tab];
        if ((opened->tabs >> tab & 1) != 0) {
            put(&kept, place, print_bits[opened->count], print_of(&kept, key));
            place += print_bits[opened->count];
        }
        for (uint32_t i = 0; i < marks && (others >> tab & 1) != 0; i++) {
            put(&kept, place_of_mark(&kept, key, i), 1, 1);
        }
    }
    return kept;
}

static bool salted(const DockLayout *layout, const Opened *opened, uint32_t held, DockKept *kept) {
    bool found = false;
    for (uint32_t salt = 0; salt < salts; salt++) {
        DockKept next = written(layout, opened, held, salt);
        uint32_t state = recalled(layout, &next, all_tabs);
        bool exact = state == (opened->tabs | (held | opened->tabs) << dock_known_most);
        if (exact || (!found && (state & dock_half_mask) == opened->tabs)) {
            *kept = next;
            found = true;
        }
        if (exact) {
            break;
        }
    }
    return found;
}

DockKept dock_keep(const DockLayout *layout, uint32_t state) {
    DockKept kept = {{0}};
    uint32_t most = dock_groups_most;
    Opened opened = first_opened(layout, state, most);
    while (!salted(layout, &opened, state >> dock_known_most, &kept) && most > 0) {
        most--;
        opened = first_opened(layout, state, most);
    }
    return kept;
}

#include "parts.h"

static bool before(const int64_t *keys, uint16_t first, uint16_t second, bool descending) {
    return descending ? keys[first] > keys[second] : keys[first] < keys[second];
}

void table_sort(const int64_t *keys, uint16_t *order, uint32_t count, bool descending) {
    uint32_t total = table_less(count, table_sort_cap);
    for (uint16_t i = 0; i < total; i++) {
        order[i] = i;
    }
    for (uint32_t i = 1; i < total; i++) {
        uint16_t moving = order[i];
        uint32_t slot = i;
        while (slot > 0 && before(keys, moving, order[slot - 1], descending)) {
            order[slot] = order[slot - 1];
            slot--;
        }
        order[slot] = moving;
    }
}

void table_sort_order(int64_t *keys, uint16_t *order, uint32_t count, bool descending) {
    uint32_t total = table_less(count, table_sort_cap);
    for (uint32_t i = 1; i < total; i++) {
        int64_t key = keys[i];
        uint16_t moving = order[i];
        uint32_t slot = i;
        while (slot > 0 && (descending ? key > keys[slot - 1] : key < keys[slot - 1])) {
            keys[slot] = keys[slot - 1];
            order[slot] = order[slot - 1];
            slot--;
        }
        keys[slot] = key;
        order[slot] = moving;
    }
}

bool table_number_passes(int64_t value, uint32_t operation, int64_t bound) {
    switch (operation) {
    case table_filter_equal: return value == bound;
    case table_filter_at_least: return value >= bound;
    case table_filter_at_most: return value <= bound;
    default: return false;
    }
}

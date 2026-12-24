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

void table_sort_order(int64_t *keys, uint8_t *order, uint32_t count, bool descending) {
    uint32_t total = table_less(count, table_sort_cap);
    for (uint32_t i = 1; i < total; i++) {
        int64_t key = keys[i];
        uint8_t moving = order[i];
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

typedef struct {
    const TableTextSort *sort;
    uint8_t moving;
    TableBytes cached;
    bool loaded;
    int64_t key;
} TextCursor;

static TableBytes read_sort_text(const TableTextSort *sort, uint16_t row, uint8_t *out) {
    if (sort->texts != 0) {
        return sort->texts[row];
    }
    uint32_t field = table_row_ref(sort->grid, row, sort->column);
    return table_read_small(sort->grid, field, out, sort->capacity);
}

static int32_t compare_cursor(TextCursor *cursor, uint16_t other) {
    const TableTextSort *sort = cursor->sort;
    if (!cursor->loaded) {
        cursor->cached = read_sort_text(sort, cursor->moving, sort->first);
        cursor->loaded = true;
    }
    TableBytes right = read_sort_text(sort, other, sort->second);
    return table_text_compare(cursor->cached, right);
}

static bool text_before(TextCursor *cursor, int64_t key, int64_t other_key, uint16_t other) {
    bool descending = cursor->sort->descending;
    if (key != other_key) {
        return descending ? key > other_key : key < other_key;
    }
    int32_t difference = compare_cursor(cursor, other);
    return descending ? difference > 0 : difference < 0;
}

static uint32_t insert_slot(TextCursor *cursor, const int64_t *keys, const uint8_t *order, uint32_t count) {
    if (text_before(cursor, cursor->key, keys[0], order[0])) {
        return 0;
    }
    if (count == 1 || !text_before(cursor, cursor->key, keys[count - 1], order[count - 1])) {
        return count;
    }
    uint32_t low = 1;
    uint32_t high = count - 1;
    while (low < high) {
        uint32_t middle = low + (high - low) / table_halves;
        if (text_before(cursor, cursor->key, keys[middle], order[middle])) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return low;
}

void table_sort_texts(int64_t *keys, uint8_t *order, uint32_t count, const TableTextSort *sort) {
    uint32_t total = table_less(count, table_sort_cap);
    for (uint32_t i = 1; i < total; i++) {
        int64_t key = keys[i];
        TextCursor cursor = {sort, order[i], {0, 0}, false, key};
        uint32_t slot = insert_slot(&cursor, keys, order, i);
        for (uint32_t index = i; index > slot; index--) {
            keys[index] = keys[index - 1];
            order[index] = order[index - 1];
        }
        keys[slot] = key;
        order[slot] = cursor.moving;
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

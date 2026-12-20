#include "tools/proofs/seed.h"

#include <string.h>

enum {
    seed_capacity = 48,
    item_count = 2,
    member_count = 1
};

typedef struct {
    uint8_t bytes[seed_capacity];
    uint32_t length;
} Seed;

static const uint8_t items_path[] = "/items";
static const uint8_t member_key[] = "name";
static const uint8_t member_text[] = "ab";

static void put_tag(Seed *seed, uint8_t tag) {
    seed->bytes[seed->length] = tag;
    seed->length++;
}

static void put_word(Seed *seed, uint32_t word) {
    memcpy(seed->bytes + seed->length, &word, sizeof word);
    seed->length += sizeof word;
}

static void put_text(Seed *seed, uint8_t tag, const uint8_t *text, uint32_t length) {
    put_tag(seed, tag);
    put_word(seed, length);
    memcpy(seed->bytes + seed->length, text, length);
    seed->length += length;
}

JuiDataStatus seed_items(JuiData *data, uint32_t surface) {
    static Seed seed;
    seed.length = 0;
    put_tag(&seed, jui_value_array);
    put_word(&seed, item_count);
    put_tag(&seed, jui_value_true);
    put_tag(&seed, jui_value_object);
    put_word(&seed, member_count);
    put_text(&seed, jui_value_key, member_key, sizeof member_key - 1);
    put_text(&seed, jui_value_string, member_text, sizeof member_text - 1);
    JuiBytes path = {items_path, sizeof items_path - 1};
    JuiBytes value = {seed.bytes, seed.length};
    return jui_data_set(data, surface, path, value);
}

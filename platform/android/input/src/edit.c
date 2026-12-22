#include <string.h>

#include "platform/android/input/input.h"

enum edit_constants { first_visible = 0x20, last_visible = 0x7e, command_meta = input_meta_control | input_meta_alt | input_meta_meta };

bool input_write_press(struct input_inbox *inbox, const struct input_key *key) {
    uint32_t code = input_key_code(key->keycode, key->meta);
    if (code == input_unidentified || !input_write_key(inbox, key)) {
        return false;
    }
    if (!key->pressed) {
        return true;
    }
    inbox->typed++;
    if (code < first_visible || code > last_visible || (key->meta & command_meta) != 0) {
        return true;
    }
    uint8_t character = (uint8_t)code;
    struct input_text kept = {key->time, input_text_compose_region, 0, 0, NULL, 0};
    struct input_text text = {key->time, input_text_commit, 0, 0, &character, 1};
    return input_write_text(inbox, &kept) && input_write_text(inbox, &text);
}

bool input_write_ime(struct input_inbox *inbox, const struct input_text *text) {
    if (text->phase != input_ime_key_down && text->phase != input_ime_key_up) {
        return input_write_text(inbox, text);
    }
    struct input_key key = {text->time, text->phase == input_ime_key_down, text->first, text->second, 0};
    return input_write_press(inbox, &key);
}

uint32_t input_edit_pack(const struct input_edit *edit, uint8_t *bytes, uint32_t capacity) {
    uint32_t words[] = {edit->edits,           edit->typed,         edit->field,         edit->flags,       edit->selection_start,
                        edit->selection_end,   edit->compose_start, edit->compose_end,   edit->length};
    _Static_assert(sizeof words == input_edit_header_bytes, "the edit header is nine words");
    if (capacity < sizeof words || edit->length > capacity - (uint32_t)sizeof words) {
        return 0;
    }
    memcpy(bytes, words, sizeof words);
    if (edit->length > 0) {
        memcpy(bytes + sizeof words, edit->text, edit->length);
    }
    return (uint32_t)sizeof words + edit->length;
}

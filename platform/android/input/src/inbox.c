#include <stddef.h>

#include "platform/android/input/input.h"

enum inbox_constants { density_baseline = 160, scale_unit = 1024 };

static const float rounding = 0.5f;

static int32_t subpixels(float pixels) {
    float scaled = pixels * (float)input_subpixels;
    return (int32_t)(scaled < 0.0f ? scaled - rounding : scaled + rounding);
}

void input_inbox_reset(struct input_inbox *inbox, uint32_t first_sequence) {
    inbox->sequence = first_sequence;
    records_writer_open(&inbox->writer, inbox->bytes, input_inbox_bytes, first_sequence);
}

static void *start(struct input_inbox *inbox, uint32_t kind) {
    void *record = records_writer_start(&inbox->writer, kind, RECORDS_NONE);
    if (record == NULL) {
        inbox->dropped++;
        inbox->writer.failed = false;
    }
    return record;
}

static bool finish(struct input_inbox *inbox) {
    if (records_writer_finish(&inbox->writer) == 0) {
        inbox->dropped++;
        inbox->writer.failed = false;
        return false;
    }
    inbox->sequence = inbox->writer.sequence;
    return true;
}

bool input_write_pointer(struct input_inbox *inbox, const struct input_pointer *pointer) {
    RecordsPointer *record = start(inbox, records_kind_pointer);
    if (record == NULL) {
        return false;
    }
    record->time = pointer->time;
    record->phase = input_pointer_phase(pointer->action);
    record->pointer = pointer->pointer < records_cap_pointer ? pointer->pointer : records_cap_pointer - 1u;
    record->pos_x = subpixels(pointer->across);
    record->pos_y = subpixels(pointer->down);
    record->delta_x = subpixels(pointer->scroll_across);
    record->delta_y = subpixels(pointer->scroll_down);
    record->buttons = pointer->buttons | (pointer->tool == input_tool_finger ? (uint32_t)records_button_touch : 0u);
    record->modifiers = input_modifiers(pointer->meta);
    return finish(inbox);
}

bool input_write_key(struct input_inbox *inbox, const struct input_key *key) {
    RecordsKey *record = start(inbox, records_kind_key);
    if (record == NULL) {
        return false;
    }
    record->time = key->time;
    record->phase = key->pressed ? records_key_down : records_key_up;
    record->code = input_key_code(key->keycode, key->meta);
    record->modifiers = input_modifiers(key->meta);
    record->flags = key->repeat > 0 ? (uint32_t)input_key_repeated : 0u;
    return finish(inbox);
}

bool input_write_text(struct input_inbox *inbox, const struct input_text *text) {
    if (text->phase == 0 || text->phase >= input_text_phase_limit) {
        return false;
    }
    RecordsText *record = start(inbox, records_kind_text);
    if (record == NULL) {
        return false;
    }
    record->time = text->time;
    record->phase = text->phase;
    record->cursor_start = text->first;
    record->cursor_end = text->second;
    record->text = records_writer_tail(&inbox->writer, text->bytes, text->length);
    return finish(inbox);
}

bool input_write_viewport(struct input_inbox *inbox, const struct input_viewport *viewport) {
    RecordsViewport *record = start(inbox, records_kind_viewport);
    if (record == NULL) {
        return false;
    }
    uint32_t density = viewport->density == 0 ? (uint32_t)density_baseline : viewport->density;
    record->time = viewport->time;
    record->width = viewport->width;
    record->height = viewport->height;
    record->scale = density * scale_unit / density_baseline;
    record->device = viewport->device;
    return finish(inbox);
}

uint32_t input_inbox_used(const struct input_inbox *inbox) {
    return inbox->writer.used;
}

bool input_write_route(struct input_inbox *inbox, uint64_t time, const uint8_t *text, uint32_t length) {
    RecordsRoute *record = start(inbox, records_kind_route);
    if (record == NULL) {
        return false;
    }
    record->time = time;
    record->route = records_writer_tail(&inbox->writer, text, length);
    return finish(inbox);
}

bool input_write_action(struct input_inbox *inbox, uint64_t time, uint32_t node, uint32_t action) {
    RecordsA11yAction *record = start(inbox, records_kind_a11y_action);
    if (record == NULL) {
        return false;
    }
    record->time = time;
    record->node = node;
    record->action = action;
    return finish(inbox);
}

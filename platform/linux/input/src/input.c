#include "platform/linux/input/input.h"

#include <string.h>

enum { text_scale_percent = 100, continuation_mask = 0xc0, continuation_bits = 0x80, records_scale_unit = 1024, first_byte_visible = 0x20, delete_byte = 0x7f, primary_button = 1, secondary_button = 2, axis_vertical = 0, command_modifiers = wayland_control | wayland_alt | wayland_super };

enum { micros_per_milli = 1000, stale_micros = 10000000 };

void linux_input_open(LinuxInput *input) {
    input->sequence = 0;
    input->buttons = 0;
    input->clock.known = false;
    input->clock.previous = 0;
    records_writer_open(&input->writer, input->bytes, sizeof input->bytes, 0);
}

const uint8_t *linux_input_records(const LinuxInput *input) {
    return input->bytes;
}

static void restart(LinuxInput *input) {
    records_writer_open(&input->writer, input->bytes, sizeof input->bytes, input->sequence);
}

static uint32_t done(LinuxInput *input) {
    input->sequence = input->writer.sequence;
    return input->writer.used;
}

static int32_t device(int32_t logical, uint32_t scale) {
    return (int32_t)((int64_t)logical * (int64_t)scale / linux_input_scale_unit);
}

static uint32_t modifiers_of(uint32_t modifiers) {
    uint32_t mapped = (modifiers & wayland_shift) != 0 ? (uint32_t)records_modifier_shift : 0u;
    mapped |= (modifiers & wayland_control) != 0 ? (uint32_t)records_modifier_control : 0u;
    mapped |= (modifiers & wayland_alt) != 0 ? (uint32_t)records_modifier_alt : 0u;
    return mapped | ((modifiers & wayland_super) != 0 ? (uint32_t)records_modifier_meta : 0u);
}

static uint32_t button_bit(uint32_t button) {
    if (button == linux_input_left_button) {
        return primary_button;
    }
    return button == linux_input_right_button ? secondary_button : 0u;
}

static uint32_t button_phase(LinuxInput *input, uint32_t bit, bool pressed) {
    uint32_t before = input->buttons;
    input->buttons = pressed ? input->buttons | bit : input->buttons & ~bit;
    if (before == 0 && input->buttons != 0) {
        return records_pointer_down;
    }
    return before != 0 && input->buttons == 0 ? records_pointer_up : records_pointer_move;
}

static uint32_t pointer_phase(LinuxInput *input, const struct wayland_input *event) {
    switch (event->kind) {
    case wayland_input_button: return button_phase(input, button_bit(event->button), event->pressed);
    case wayland_input_scroll: return records_pointer_scroll;
    case wayland_input_leave:
        input->buttons = 0;
        return records_pointer_cancel;
    default: return records_pointer_move;
    }
}

static uint64_t event_time(LinuxInputClock *clock, const struct wayland_input *event, uint64_t now) {
    if (!event->timed) {
        return now;
    }
    int64_t read = (int64_t)now;
    clock->event = clock->known ? clock->event + (int64_t)(int32_t)(event->time_ms - clock->last_ms) * micros_per_milli : (int64_t)event->time_ms * micros_per_milli;
    int64_t behind = read - (clock->event + clock->offset);
    if (!clock->known || behind < 0 || behind > stale_micros) {
        clock->offset = read - clock->event;
    }
    clock->known = true;
    clock->last_ms = event->time_ms;
    uint64_t mapped = (uint64_t)(clock->event + clock->offset);
    clock->previous = mapped > clock->previous ? mapped : clock->previous;
    return clock->previous;
}

static void pointer(LinuxInput *input, const struct wayland_input *event, const LinuxInputPlace *place) {
    if (event->kind == wayland_input_button && button_bit(event->button) == 0) {
        return;
    }
    uint32_t phase = pointer_phase(input, event);
    RecordsPointer *record = records_writer_start(&input->writer, records_kind_pointer, RECORDS_NONE);
    if (record == NULL) {
        return;
    }
    record->time = event_time(&input->clock, event, place->time);
    record->phase = phase;
    record->pos_x = device(event->across, place->scale);
    record->pos_y = device(event->down - place->top, place->scale);
    int32_t delta = event->kind == wayland_input_scroll ? device(event->caret, place->scale) : 0;
    record->delta_x = event->button == axis_vertical ? 0 : delta;
    record->delta_y = event->button == axis_vertical ? delta : 0;
    record->buttons = input->buttons;
    record->modifiers = modifiers_of(event->modifiers);
    (void)records_writer_finish(&input->writer);
}

static void text(LinuxInput *input, const struct wayland_input *event, uint32_t phase, uint64_t time) {
    RecordsText *record = records_writer_start(&input->writer, records_kind_text, RECORDS_NONE);
    if (record == NULL) {
        return;
    }
    uint32_t caret = event->caret >= 0 && (uint32_t)event->caret <= event->length ? (uint32_t)event->caret : event->length;
    record->time = time;
    record->phase = phase;
    record->cursor_start = caret;
    record->cursor_end = caret;
    record->text = records_writer_tail(&input->writer, event->text, event->length);
    (void)records_writer_finish(&input->writer);
}

static uint32_t whole_characters(const uint8_t *text, uint32_t length) {
    uint32_t kept = length < linux_input_paste_bytes ? length : linux_input_paste_bytes;
    while (kept < length && kept > 0 && (text[kept] & continuation_mask) == continuation_bits) {
        kept--;
    }
    return kept;
}

uint32_t linux_input_paste(LinuxInput *input, const uint8_t *text, uint32_t length, uint64_t time, uint32_t *taken) {
    restart(input);
    *taken = whole_characters(text, length);
    RecordsText *record = records_writer_start(&input->writer, records_kind_text, RECORDS_NONE);
    if (record != NULL && *taken > 0) {
        record->time = time;
        record->phase = records_text_commit;
        record->cursor_start = *taken;
        record->cursor_end = *taken;
        record->text = records_writer_tail(&input->writer, text, *taken);
        (void)records_writer_finish(&input->writer);
    }
    return done(input);
}

uint32_t linux_input_a11y_action(LinuxInput *input, uint32_t node, uint32_t action, uint64_t time) {
    restart(input);
    RecordsA11yAction *record = records_writer_start(&input->writer, records_kind_a11y_action, RECORDS_NONE);
    if (record != NULL) {
        record->time = time;
        record->node = node;
        record->action = action;
        record->argument = 0;
        (void)records_writer_finish(&input->writer);
    }
    return done(input);
}

static bool typed(const struct wayland_input *event) {
    uint8_t first = (uint8_t)event->text[0];
    bool command = (event->modifiers & command_modifiers) != 0;
    return event->length > 0 && first >= first_byte_visible && first != delete_byte && !command;
}

static void key(LinuxInput *input, const struct wayland_input *event, uint64_t time) {
    uint32_t code = linux_input_key_code(event);
    if (code != 0) {
        RecordsKey *record = records_writer_start(&input->writer, records_kind_key, RECORDS_NONE);
        if (record != NULL) {
            record->time = time;
            record->phase = event->pressed ? records_key_down : records_key_up;
            record->code = code;
            record->modifiers = modifiers_of(event->modifiers);
            record->flags = event->repeated ? 1u : 0u;
            (void)records_writer_finish(&input->writer);
        }
    }
    if (event->pressed && typed(event)) {
        text(input, event, records_text_commit, time);
    }
}

uint32_t linux_input_event(LinuxInput *input, const struct wayland_input *event, const LinuxInputPlace *place) {
    restart(input);
    switch (event->kind) {
    case wayland_input_move:
    case wayland_input_button:
    case wayland_input_scroll:
    case wayland_input_leave: pointer(input, event, place); break;
    case wayland_input_key: key(input, event, place->time); break;
    case wayland_input_text: text(input, event, records_text_commit, place->time); break;
    case wayland_input_preedit: text(input, event, records_text_preedit, place->time); break;
    default: break;
    }
    return done(input);
}

uint32_t linux_input_viewport(LinuxInput *input, const struct wayland_size *size, int32_t top, uint64_t time) {
    restart(input);
    RecordsViewport *record = records_writer_start(&input->writer, records_kind_viewport, RECORDS_NONE);
    if (record != NULL) {
        int32_t height = size->buffer_height - device(top, size->scale) / linux_input_subpixels;
        record->time = time;
        record->width = size->buffer_width > 0 ? (uint32_t)size->buffer_width : 0u;
        record->height = height > 0 ? (uint32_t)height : 0u;
        record->scale = size->scale * records_scale_unit / linux_input_scale_unit;
        record->device = records_device_window;
        (void)records_writer_finish(&input->writer);
    }
    return done(input);
}

uint32_t linux_input_preferences(LinuxInput *input, uint32_t scheme, uint64_t time) {
    restart(input);
    RecordsPreferences *record = records_writer_start(&input->writer, records_kind_preferences, RECORDS_NONE);
    if (record != NULL) {
        record->time = time;
        record->scheme = scheme;
        record->text_scale = text_scale_percent;
        record->scroll = records_scroll_desktop;
        (void)records_writer_finish(&input->writer);
    }
    return done(input);
}

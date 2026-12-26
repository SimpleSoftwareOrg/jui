#include <string.h>

#include "runner.h"

enum {
    beside_across = 70,
    beside_down = 40,
    beside_step = 9,
    beside_number = 9
};

static uint32_t presses;

static bool first_finger(JuiBytes record, RecordsPointer *pointer) {
    RecordsHeader header;
    memcpy(&header, record.bytes, sizeof header);
    if (header.kind != records_kind_pointer || record.length < sizeof *pointer) {
        return false;
    }
    memcpy(pointer, record.bytes, sizeof *pointer);
    return (pointer->buttons & records_button_touch) != 0 && pointer->pointer == 0 && pointer->phase != records_pointer_scroll;
}

static bool second(const RecordsPointer *first, uint32_t phase, int32_t steps) {
    RecordsPointer pointer = *first;
    pointer.phase = phase;
    pointer.pointer = beside_number;
    pointer.pos_x += (beside_across + steps * beside_step) * jui_pointer_unit;
    pointer.pos_y += (beside_down + steps * beside_step) * jui_pointer_unit;
    _Alignas(8) uint8_t bytes[sizeof pointer];
    memcpy(bytes, &pointer, sizeof pointer);
    JuiBytes record = {bytes, sizeof bytes};
    return session_apply(record) == jui_apply_ok;
}

static bool after(const RecordsPointer *first, bool lifts_first) {
    if (first->phase == records_pointer_down) {
        presses++;
        return second(first, records_pointer_down, 0) && second(first, records_pointer_move, 1);
    }
    bool lifts = first->phase == records_pointer_up;
    bool moved = (lifts && lifts_first) || second(first, records_pointer_move, 2);
    return moved && (!lifts || lifts_first || second(first, records_pointer_up, 2));
}

JuiApplyStatus runner_person(JuiBytes record) {
    RecordsPointer first;
    if (!runner_beside() || !first_finger(record, &first)) {
        return session_apply(record);
    }
    bool lifts_first = presses % 2 == 0;
    bool fine = first.phase != records_pointer_up || !lifts_first || second(&first, records_pointer_up, 1);
    JuiApplyStatus status = session_apply(record);
    fine = after(&first, lifts_first) && fine;
    return fine ? status : jui_apply_malformed;
}

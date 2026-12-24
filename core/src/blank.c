#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/frame/shown.h"
#include "core/src/internal.h"
#include "records/records.h"

enum {
    us_per_ms = 1000,
    pointer_mask = 31,
    code_enter = records_key_named_base + records_named_enter
};

typedef struct {
    uint64_t from;
    uint32_t pressed;
    bool returned;
} Blank;

static Blank blank = {UINT64_MAX, 0, false};

void core_blank_reset(void) {
    blank = (Blank){UINT64_MAX, 0, false};
}

void core_blank_lost(uint32_t time_ms) {
    uint64_t from = (uint64_t)time_ms * us_per_ms + jui_shown_us;
    blank.from = from < blank.from ? from : blank.from;
    blank.returned = false;
}

void core_blank_returned(void) {
    blank.returned = true;
}

void core_blank_drawn(void) {
    blank.from = blank.returned ? UINT64_MAX : blank.from;
}

static bool pointer_unseen(const RecordsPointer *pointer) {
    uint32_t bit = 1u << (pointer->pointer & pointer_mask);
    if (pointer->phase == records_pointer_down) {
        blank.pressed = pointer->time >= blank.from ? blank.pressed | bit : blank.pressed & ~bit;
    }
    bool unseen = (blank.pressed & bit) != 0;
    if (pointer->phase == records_pointer_up || pointer->phase == records_pointer_cancel) {
        blank.pressed &= ~bit;
    }
    return unseen;
}

static bool edits(JuiEngine *engine, const RecordsKey *key) {
    JuiEditState state;
    bool focused = jui_frame_edit_state(engine, &state);
    bool breaks_line = (engine->frame.editor_style & sdk_text_one_line) == 0 && (key->modifiers & ~(uint32_t)records_modifier_shift) == 0;
    return focused && (key->code != code_enter || breaks_line);
}

bool core_blank_refuses(JuiEngine *engine, JuiBytes record, uint32_t kind) {
    RecordsPointer pointer;
    RecordsKey key;
    if (kind == records_kind_pointer && record.length >= sizeof pointer) {
        memcpy(&pointer, record.bytes, sizeof pointer);
        return pointer_unseen(&pointer);
    }
    if (kind == records_kind_key && record.length >= sizeof key) {
        memcpy(&key, record.bytes, sizeof key);
        return key.phase == records_key_down && key.time >= blank.from && !edits(engine, &key);
    }
    return false;
}

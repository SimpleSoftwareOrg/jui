#include "parts.h"

enum { by_mouse = records_cap_pointer };

static uint32_t who(const RecordsPointer *pointer) {
    return (pointer->buttons & records_button_touch) != 0 ? pointer->pointer : by_mouse;
}

bool jui_engine_follows(const JuiEngine *engine, const RecordsPointer *pointer) {
    return who(pointer) == engine->drag.follows;
}

bool settle_beside(JuiEngine *engine, const RecordsPointer *pointer) {
    JuiDrag *drag = &engine->drag;
    uint32_t came = who(pointer);
    if (pointer->phase == records_pointer_down && (!drag->held || came == 0 || came == by_mouse)) {
        drag->follows = came;
    }
    bool rests = came == by_mouse && !drag->held;
    return came != drag->follows && !rests && pointer->phase != records_pointer_scroll;
}

bool settle_user_input(uint32_t kind) {
    return kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text || kind == records_kind_a11y_action;
}

static uint32_t phase_of(const RecordsHeader *header) {
    const RecordsPointer *pointer = (const void *)header;
    return header->kind == records_kind_pointer ? pointer->phase : records_pointer_up;
}

static bool page_behind(const JuiEngine *engine, const RecordsHeader *header) {
    bool selects = phase_of(header) == records_pointer_move && engine->focus.selecting;
    bool new_words = engine->edit_noted.length != 0;
    return (header->kind != records_kind_pointer || selects) && (engine->tree_unsettled || new_words);
}

static bool page_replaced(const JuiEngine *engine) {
    return engine->frame.nodes != 0 && jui_component_surface(&engine->tables, engine->frame.row[0]) != engine->surface;
}

bool settle_first(const JuiEngine *engine, const RecordsHeader *header) {
    uint32_t phase = phase_of(header);
    bool judged_as_shown = phase == records_pointer_down && engine->data_unsettled;
    bool picks_an_item = phase == records_pointer_up && (engine->data_unsettled || page_replaced(engine));
    return settle_user_input(header->kind) && !judged_as_shown && (engine->input_unsettled || picks_an_item || page_behind(engine, header));
}

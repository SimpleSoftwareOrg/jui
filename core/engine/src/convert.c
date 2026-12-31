#include "shown.h"

#include "core/frame/acts.h"
#include "core/host/host.h"
#include "text/layout/layout.h"

#include <string.h>

enum {
    key_flag_repeated = 1,
    code_a = 'a',
    code_c = 'c',
    code_v = 'v',
    code_x = 'x',
    code_y = 'y',
    code_z = 'z',
    code_space = ' ',
    upper_a = 'A',
    upper_z = 'Z',
    letter_case = 'a' - 'A',
    code_enter = records_key_named_base + records_named_enter,
    code_backspace = records_key_named_base + records_named_backspace,
    code_delete = records_key_named_base + records_named_delete,
    code_tab = records_key_named_base + records_named_tab,
    code_escape = records_key_named_base + records_named_escape,
    code_left = records_key_named_base + records_named_arrow_left,
    code_right = records_key_named_base + records_named_arrow_right,
    code_up = records_key_named_base + records_named_arrow_up,
    code_down = records_key_named_base + records_named_arrow_down,
    code_home = records_key_named_base + records_named_home,
    code_end = records_key_named_base + records_named_end,
    code_page_up = records_key_named_base + records_named_page_up,
    code_page_down = records_key_named_base + records_named_page_down,
    code_application = records_key_named_base + records_named_context_menu,
    code_f10 = records_key_named_base + records_named_f10,
    key_pair = 2
};

static uint32_t device(uint32_t pixels, uint32_t scale) {
    uint32_t clamped = pixels < sdk_pack_mask ? pixels : sdk_pack_mask;
    return clamped * jui_scale_unit / (scale > 0 ? scale : jui_scale_unit);
}

static uint32_t position_of(const JuiEngine *engine, int32_t position) {
    uint32_t magnitude = 0;
    if (position > 0) {
        memcpy(&magnitude, &position, sizeof magnitude);
    }
    return device(magnitude / jui_pointer_unit, engine->scale);
}

static uint32_t raw_of(const JuiEngine *engine, int32_t position) {
    uint32_t most = sdk_pack_mask * jui_pointer_unit;
    uint32_t raw = position > 0 ? (uint32_t)position : 0;
    return engine->scale > jui_scale_unit ? parts_min(raw, most) : position_of(engine, position) * jui_pointer_unit;
}

static uint32_t scroll_of(const JuiEngine *engine, int32_t delta) {
    int32_t magnitude = delta < 0 ? -delta : delta;
    uint32_t amount = position_of(engine, magnitude);
    return delta < 0 ? amount | sdk_scroll_back : amount;
}

static uint32_t phase_of(uint32_t phase) {
    switch (phase) {
    case records_pointer_down: return jui_pointer_down;
    case records_pointer_up: return jui_pointer_up;
    case records_pointer_scroll: return jui_pointer_scroll;
    case records_pointer_cancel: return jui_pointer_leave;
    default: return jui_pointer_move;
    }
}

static JuiApplyStatus pointer(JuiEngine *engine, const RecordsPointer *record) {
    engine->input_modifiers = record->modifiers;
    PointerInput input = {phase_of(record->phase), sdk_point(position_of(engine, record->pos_x), position_of(engine, record->pos_y)),
                          0, record->time, record->buttons, record->modifiers};
    engine->drag.raw[sdk_axis_horizontal] = raw_of(engine, record->pos_x);
    engine->drag.raw[sdk_axis_vertical] = raw_of(engine, record->pos_y);
    const int32_t deltas[] = {record->delta_y, record->delta_x};
    bool wheel = input.phase == jui_pointer_scroll;
    bool across = wheel && record->delta_x != 0;
    bool shifted = wheel && !across && (record->modifiers & records_modifier_shift) != 0;
    for (uint32_t axis = across && record->delta_y == 0 ? 1 : 0; axis <= (across ? 1 : 0); axis++) {
        input.amount = scroll_of(engine, deltas[axis]) | (axis == 1 || shifted ? sdk_scroll_sideways : 0);
        input_pointer(engine, &input);
    }
    return jui_apply_ok;
}

static const uint8_t key_codes[][key_pair] = {
    {records_named_enter, sdk_key_enter},     {records_named_backspace, sdk_key_backspace},
    {records_named_delete, sdk_key_delete},   {records_named_arrow_left, sdk_key_left},
    {records_named_arrow_right, sdk_key_right}, {records_named_home, sdk_key_home},
    {records_named_end, sdk_key_end},         {records_named_tab, sdk_key_tab},
    {records_named_page_up, sdk_key_page_up}, {records_named_page_down, sdk_key_page_down},
    {records_named_arrow_up, sdk_key_up},     {records_named_arrow_down, sdk_key_down},
    {records_named_escape, sdk_key_escape},
};

static uint32_t plain_key(uint32_t code) {
    if (code == code_space) {
        return sdk_key_space;
    }
    if (code < records_key_named_base) {
        return 0;
    }
    uint32_t named = code - records_key_named_base;
    for (uint32_t i = 0; i < sizeof key_codes / sizeof key_codes[0]; i++) {
        if (key_codes[i][0] == named) {
            return key_codes[i][1];
        }
    }
    return 0;
}

static bool context_key(uint32_t code, uint32_t modifiers) {
    return code == code_application || (code == code_f10 && (modifiers & records_modifier_shift) != 0);
}

static const uint8_t command_codes[][key_pair] = {
    {code_a, sdk_key_select_all}, {code_c, sdk_key_copy}, {code_x, sdk_key_cut}, {code_v, sdk_key_paste},
    {code_z, sdk_key_undo}, {code_y, sdk_key_redo},
};

typedef struct {
    uint8_t key;
    uint8_t plain;
    uint8_t shifted;
    uint8_t word;
    uint8_t word_shifted;
} Chord;

static const Chord chords[] = {
    {sdk_key_left, sdk_key_left, sdk_key_select_left, sdk_key_word_left, sdk_key_select_word_left},
    {sdk_key_right, sdk_key_right, sdk_key_select_right, sdk_key_word_right, sdk_key_select_word_right},
    {sdk_key_home, sdk_key_home, sdk_key_select_home, sdk_key_text_start, sdk_key_select_text_start},
    {sdk_key_end, sdk_key_end, sdk_key_select_end, sdk_key_text_end, sdk_key_select_text_end},
    {sdk_key_up, sdk_key_up, sdk_key_select_up, sdk_key_up, sdk_key_select_up},
    {sdk_key_down, sdk_key_down, sdk_key_select_down, sdk_key_down, sdk_key_select_down},
    {sdk_key_backspace, sdk_key_backspace, sdk_key_backspace, sdk_key_erase_word_back, sdk_key_erase_word_back},
    {sdk_key_delete, sdk_key_delete, sdk_key_delete, sdk_key_erase_word_forward, sdk_key_erase_word_forward},
    {sdk_key_tab, sdk_key_tab, sdk_key_back_tab, 0, 0},
};

static const Chord meta_chords[] = {
    {sdk_key_left, sdk_key_home, sdk_key_select_home, 0, 0},
    {sdk_key_right, sdk_key_end, sdk_key_select_end, 0, 0},
    {sdk_key_up, sdk_key_text_start, sdk_key_select_text_start, 0, 0},
    {sdk_key_down, sdk_key_text_end, sdk_key_select_text_end, 0, 0},
};

static uint32_t lower_case(uint32_t code) {
    return code >= upper_a && code <= upper_z ? code + letter_case : code;
}

static uint32_t command_key(uint32_t typed, bool shift) {
    uint32_t code = lower_case(typed);
    for (uint32_t i = 0; i < sizeof command_codes / sizeof command_codes[0]; i++) {
        if (command_codes[i][0] == code) {
            return command_codes[i][1] == sdk_key_undo && shift ? sdk_key_redo : command_codes[i][1];
        }
    }
    return 0;
}

static const Chord *chord_of(const Chord *table, uint32_t count, uint32_t key) {
    for (uint32_t i = 0; i < count; i++) {
        if (table[i].key == key) {
            return &table[i];
        }
    }
    return 0;
}

static uint32_t chorded(const Chord *chord, bool shift, bool word) {
    if (word) {
        return shift ? chord->word_shifted : chord->word;
    }
    return shift ? chord->shifted : chord->plain;
}

__attribute__((noinline)) static uint32_t key_of(uint32_t code, uint32_t modifiers) {
    bool shift = (modifiers & records_modifier_shift) != 0;
    bool control = (modifiers & records_modifier_control) != 0;
    bool meta = (modifiers & records_modifier_meta) != 0;
    uint32_t key = plain_key(code);
    const Chord *by_meta = meta ? chord_of(meta_chords, sizeof meta_chords / sizeof meta_chords[0], key) : 0;
    if (by_meta != 0) {
        return chorded(by_meta, shift, false);
    }
    uint32_t command = control || meta ? command_key(code, shift) : 0;
    if (command != 0 || meta) {
        return command;
    }
    const Chord *chord = chord_of(chords, sizeof chords / sizeof chords[0], key);
    if (chord == 0) {
        return control ? 0 : key;
    }
    return chorded(chord, shift, control || (modifiers & records_modifier_alt) != 0);
}

static JuiApplyStatus key_pressed(JuiEngine *engine, const RecordsKey *record) {
    engine->input_modifiers = record->modifiers;
    uint32_t mapped = key_of(record->code, record->modifiers);
    bool down = record->phase == records_key_down;
    if (down && (collection_key(engine, record) || shortcut_key(engine, record, mapped))) {
        return jui_apply_ok;
    }
    if (record->phase == records_key_down && context_key(record->code, record->modifiers)) {
        input_context(engine);
    } else if (record->phase == records_key_down && mapped != 0) {
        shown_expect(engine, engine->focus.row, engine->focus.item, record->time);
        input_key(engine, mapped);
    }
    return jui_apply_ok;
}

static JuiApplyStatus key(JuiEngine *engine, const RecordsKey *record) {
    engine->key_repeated = (record->flags & key_flag_repeated) != 0;
    JuiApplyStatus status = key_pressed(engine, record);
    engine->key_repeated = false;
    return status;
}

static JuiApplyStatus text(JuiEngine *engine, const RecordsText *record) {
    JuiTextInput input = {record->phase, jui_span_bytes(&record->header, record->text), record->cursor_start, record->cursor_end};
    bool commit = record->phase == records_text_commit;
    uint32_t length = jui_frame_editor_text(engine, &input);
    struct text_span span = {input.text.bytes, length};
    engine->focus.caret_reveal = jui_reveal_field;
    for (uint32_t offset = 0; commit && offset < span.length;) {
        input_text(engine, text_decode(span, &offset));
    }
    if (commit && length < input.text.length) {
        jui_frame_editor_cut(engine);
    }
    return jui_apply_ok;
}

static JuiApplyStatus viewport(JuiEngine *engine, const RecordsViewport *record) {
    engine->viewport_record = *record;
    jui_host_phone((record->device & records_device_phone) != 0);
    uint32_t scale = record->scale > 0 ? record->scale : jui_scale_unit;
    if (scale != engine->scale) {
        engine->drag.fine = 0;
        engine->drag.pressed = false;
        engine->drag.dragging = false;
    }
    engine->scale = scale;
    SdkSize viewport = sdk_size(device(record->width, engine->scale), device(record->height, engine->scale));
    if (sdk_width(viewport) != sdk_width(engine->viewport)) {
        turn_keep(engine, false);
    }
    notice_window(engine, viewport);
    return jui_apply_ok;
}

static JuiApplyStatus preferences(JuiEngine *engine, const RecordsPreferences *record) {
    bool chosen = jui_host_preferences(record->scheme, record->contrast, record->motion, record->text_scale);
    engine->preferences_record = chosen ? *record : engine->preferences_record;
    return chosen ? jui_apply_ok : jui_apply_malformed;
}

static JuiApplyStatus noticed(JuiEngine *engine, JuiApplyStatus status) {
    JuiFrame *frame = &engine->frame;
    if (frame->editor_changed) {
        engine->focus.caret_reveal = jui_reveal_field;
        uint32_t used = parts_event(engine, frame->editor_node, sdk_event_change, 0);
        (void)used;
        frame->editor_changed = false;
        jui_frame_editor_settled(engine);
    }
    return status;
}

static JuiApplyStatus frame_arrived(JuiEngine *engine, const RecordsFrame *tick) {
    engine->wall = tick->wall;
    scroll_tick(engine, tick->time);
    return jui_apply_ok;
}

static JuiSent *sent_before(JuiEngine *engine, uint32_t back) {
    return &engine->sent[(engine->sent_next - back) % jui_sent_cap];
}

static bool twice(const JuiSent *sent, const JuiSent *before) {
    bool soon = sent->time < before->time + jui_meant_again_us;
    return soon && sent->name == before->name && sent->item == before->item && sent->slot == before->slot && sent->payload == before->payload;
}

static uint32_t lost_last(JuiEngine *engine, JuiSent *lost) {
    uint32_t count = 0;
    while (count < jui_sent_cap && sent_before(engine, count + 1)->lost) {
        count++;
    }
    uint32_t kept = 0;
    for (uint32_t back = count; back > 0; back--) {
        JuiSent *sent = sent_before(engine, back);
        const JuiSent *before = sent_before(engine, back + 1);
        if (back == jui_sent_cap || !twice(sent, before)) {
            lost[kept] = *sent;
            kept++;
        }
        sent->lost = false;
        sent->sequence = 0;
    }
    return kept;
}

static uint32_t target_named(const JuiEngine *engine, const JuiSent *sent) {
    const JuiTables *tables = &engine->tables;
    const JuiFrame *frame = &engine->frame;
    uint32_t row = engine->surface != jui_row_none ? jui_component_named(tables, engine->surface, sent->name) : jui_row_none;
    if (row == jui_row_none || jui_component_kind(tables, row) != sent->kind || jui_component_catalog(tables, row) != sent->catalog) {
        return jui_row_none;
    }
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    uint32_t target = parts_target_of(frame, row, sent->item);
    return target >= floor ? target : jui_row_none;
}

static void press_again(JuiEngine *engine, const JuiSent *sent) {
    frame_now(engine);
    engine->input_unsettled = true;
    uint32_t target = target_named(engine, sent);
    if (target == jui_row_none || !jui_frame_sends(engine, engine->frame.targets[target].node, sent)) {
        return;
    }
    uint32_t cause = engine->input_cause;
    JuiMeant meant = engine->meant;
    engine->meant = (JuiMeant){.place = parts_nowhere, .told = parts_nowhere};
    engine->input_cause = sent->input;
    uint32_t used = parts_event(engine, engine->frame.targets[target].node, sdk_event_key, sdk_key_enter);
    (void)used;
    engine->input_cause = cause;
    engine->meant = meant;
}

static void act_lost(JuiEngine *engine, uint32_t sequence) {
    for (uint32_t i = 0; i < jui_sent_cap; i++) {
        engine->sent[i].lost = engine->sent[i].lost || engine->sent[i].sequence == sequence;
    }
    if (sent_before(engine, 1)->sequence != sequence) {
        return;
    }
    JuiSent lost[jui_sent_cap];
    uint32_t count = lost_last(engine, lost);
    for (uint32_t i = 0; i < count; i++) {
        press_again(engine, &lost[i]);
    }
}

static JuiApplyStatus told(JuiEngine *engine, const RecordsError *record, uint32_t kind) {
    if (kind != records_kind_error) {
        return jui_apply_unknown_kind;
    }
    if (record->code != records_code_act_lost) {
        return notice_refused(engine, record);
    }
    if (record->header.cause != 0) {
        act_lost(engine, record->header.cause);
        return jui_apply_ok;
    }
    engine->say_next = jui_said_lost;
    return jui_apply_ok;
}

static JuiApplyStatus converted(JuiEngine *engine, const void *view, uint32_t kind) {
    switch (kind) {
    case records_kind_pointer: return noticed(engine, pointer(engine, view));
    case records_kind_key: return noticed(engine, key(engine, view));
    case records_kind_text: return noticed(engine, text(engine, view));
    case records_kind_viewport: return viewport(engine, view);
    case records_kind_preferences: return preferences(engine, view);
    case records_kind_a11y_action: return noticed(engine, access_action(engine, view));
    case records_kind_route: return route_arrived(engine, view);
    case records_kind_frame: return frame_arrived(engine, view);
    default: return told(engine, view, kind);
    }
}

JuiApplyStatus convert_input(JuiEngine *engine, const void *view, uint32_t kind) {
    bool refused = engine->text_refused && kind == records_kind_text;
    engine->text_refused = false;
    engine->frame.editor_changed = false;
    return refused ? jui_apply_ok : converted(engine, view, kind);
}

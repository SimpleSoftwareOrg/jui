#include "parts.h"

#include "core/host/host.h"

#include <string.h>

enum {
    usage_a = 0x04,
    usage_enter = 0x28,
    usage_backspace = 0x2a,
    usage_tab = 0x2b,
    usage_space = 0x2c,
    usage_home = 0x4a,
    usage_delete = 0x4c,
    usage_end = 0x4d,
    usage_right = 0x4f,
    usage_left = 0x50,
    usage_page_up = 0x4b,
    usage_page_down = 0x4e,
    usage_down = 0x51,
    usage_up = 0x52,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    six_bits = 6,
    low_six = 0x3f,
    lead_two_bits = 0x1f,
    lead_three_bits = 0x0f,
    lead_four_bits = 0x07,
    lead_three = 0xe0,
    lead_four = 0xf0,
    scroll_back = 1 << sdk_pack_shift,
    key_pair = 2,
    usage_escape = 0x29,
    usage_f10 = 0x43,
    usage_application = 0x65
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

static uint32_t scroll_of(const JuiEngine *engine, int32_t delta) {
    int32_t magnitude = delta < 0 ? -delta : delta;
    uint32_t amount = position_of(engine, magnitude);
    return delta < 0 ? amount | scroll_back : amount;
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
    PointerInput input = {phase_of(record->phase), sdk_point(position_of(engine, record->pos_x), position_of(engine, record->pos_y)),
                          scroll_of(engine, record->delta_y), record->time, record->buttons};
    input_pointer(engine, &input);
    return jui_apply_ok;
}

static const uint32_t key_usages[][key_pair] = {
    {usage_enter, sdk_key_enter}, {usage_space, sdk_key_space}, {usage_backspace, sdk_key_backspace},
    {usage_delete, sdk_key_delete}, {usage_left, sdk_key_left}, {usage_right, sdk_key_right},
    {usage_home, sdk_key_home}, {usage_end, sdk_key_end}, {usage_tab, sdk_key_tab},
    {usage_page_up, sdk_key_page_up}, {usage_page_down, sdk_key_page_down}, {usage_up, sdk_key_up},
    {usage_down, sdk_key_down}, {usage_escape, sdk_key_escape},
};

static uint32_t plain_key(uint32_t code) {
    for (uint32_t i = 0; i < sizeof key_usages / sizeof key_usages[0]; i++) {
        if (key_usages[i][0] == code) {
            return key_usages[i][1];
        }
    }
    return 0;
}

static bool context_key(uint32_t code, uint32_t modifiers) {
    return code == usage_application || (code == usage_f10 && (modifiers & records_modifier_shift) != 0);
}

static uint32_t key_of(uint32_t code, uint32_t modifiers) {
    bool shift = (modifiers & records_modifier_shift) != 0;
    bool command = (modifiers & (records_modifier_control | records_modifier_meta)) != 0;
    uint32_t key = plain_key(code);
    if (command) {
        return code == usage_a ? sdk_key_select_all : 0;
    }
    if (shift && (key == sdk_key_tab || key == sdk_key_left || key == sdk_key_right)) {
        return key == sdk_key_tab ? sdk_key_back_tab : key == sdk_key_left ? sdk_key_select_left : sdk_key_select_right;
    }
    return key;
}

static JuiApplyStatus key(JuiEngine *engine, const RecordsKey *record) {
    uint32_t mapped = key_of(record->code, record->modifiers);
    if (record->phase == records_key_down && context_key(record->code, record->modifiers)) {
        input_context(engine);
    } else if (record->phase == records_key_down && mapped != 0) {
        input_key(engine, mapped);
    }
    return jui_apply_ok;
}

static uint32_t lead_bits(uint8_t byte) {
    if (byte >= lead_four) {
        return byte & lead_four_bits;
    }
    return byte >= lead_three ? byte & lead_three_bits : byte & lead_two_bits;
}

static JuiApplyStatus text(JuiEngine *engine, const RecordsText *record) {
    const uint8_t *bytes = records_span_bytes(&record->header, record->text);
    uint32_t point = 0;
    for (uint32_t i = 0; record->phase == records_text_commit && i < record->text.length; i++) {
        bool continuation = (bytes[i] & continuation_mask) == continuation_mark;
        point = continuation ? point << six_bits | (bytes[i] & low_six) : (bytes[i] < continuation_mark ? bytes[i] : lead_bits(bytes[i]));
        bool last = i + 1 == record->text.length || (bytes[i + 1] & continuation_mask) != continuation_mark;
        if (last) {
            input_text(engine, point);
        }
    }
    return jui_apply_ok;
}

static JuiApplyStatus viewport(JuiEngine *engine, const RecordsViewport *record) {
    engine->viewport_record = *record;
    engine->scale = record->scale > 0 ? record->scale : jui_scale_unit;
    engine->viewport = sdk_size(device(record->width, engine->scale), device(record->height, engine->scale));
    return jui_apply_ok;
}

static JuiApplyStatus preferences(JuiEngine *engine, const RecordsPreferences *record) {
    bool chosen = jui_host_preferences(record->scheme, record->contrast, record->motion, record->text_scale);
    engine->preferences_record = chosen ? *record : engine->preferences_record;
    return chosen ? jui_apply_ok : jui_apply_malformed;
}

JuiApplyStatus convert_input(JuiEngine *engine, const void *view, uint32_t kind) {
    const RecordsFrame *tick = view;
    switch (kind) {
    case records_kind_pointer: return pointer(engine, view);
    case records_kind_key: return key(engine, view);
    case records_kind_text: return text(engine, view);
    case records_kind_viewport: return viewport(engine, view);
    case records_kind_preferences: return preferences(engine, view);
    case records_kind_frame:
        engine->wall = tick->wall;
        scroll_tick(engine, tick->time);
        input_tick(engine);
        return jui_apply_ok;
    default: return jui_apply_unknown_kind;
    }
}

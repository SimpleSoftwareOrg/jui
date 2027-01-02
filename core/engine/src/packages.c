#include "parts.h"

#include "core/frame/motion.h"

#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/panels.h"
#include "core/frame/window.h"
#include "core/frame/acts.h"
#include "rt/conv.h"

static uint32_t kind_of(const JuiEngine *engine, uint32_t node) {
    if (node >= engine->frame.nodes || jui_basic_package.abi_hash != sdk_abi_hash) {
        return jui_basic_kind_count;
    }
    return parts_min(page_basic_kind(engine, node), jui_basic_kind_count);
}

static const SdkComponent *row_part(const JuiEngine *engine, uint32_t row) {
    uint32_t kind = jui_component_kind(&engine->tables, row);
    const SdkPackage *package = jui_frame_package_of(engine, row);
    return package != 0 && kind < package->component_count ? &package->components[kind] : 0;
}

static const SdkComponent *loaded_part(const JuiEngine *engine, uint32_t node) {
    return node < engine->frame.nodes ? row_part(engine, engine->frame.row[node]) : 0;
}

bool parts_says(const JuiEngine *engine, uint32_t row, uint32_t fact) {
    const SdkComponent *part = row_part(engine, row);
    return part != 0 && (part->value & fact) != 0;
}

static const SdkComponent *own_part(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = kind_of(engine, node);
    return kind < jui_basic_kind_count ? &jui_basic_components[kind] : loaded_part(engine, node);
}

uint32_t parts_scrolls(const JuiEngine *engine, uint32_t node) {
    const SdkComponent *part = own_part(engine, node);
    return part != 0 ? part->value & (sdk_value_scrolls_all | sdk_value_scrolls_rest) : 0;
}

static const SdkComponent *part_of(const JuiEngine *engine, uint32_t node) {
    const SdkComponent *part = own_part(engine, node);
    bool pane = part != 0 && (part->value & (sdk_value_scrolls_all | sdk_value_scrolls_rest)) != 0 && jui_frame_is_pane(&engine->frame, node);
    return pane ? 0 : part;
}

static const int64_t number_most = INT32_MAX;
static const int64_t wide_most = 9007199254740991;

static bool holds(uint32_t node, uint32_t value, uint32_t slot) {
    bool wide = (value & sdk_value_wide) != 0;
    return (value & (sdk_value_number | sdk_value_wide)) == 0 || jui_frame_holds(node, slot, wide ? wide_most : number_most);
}

static JuiEngine *call_part(JuiEngine *engine, uint32_t node, const SdkComponent *part) {
    engine->call_catalog = jui_component_catalog(&engine->tables, engine->frame.row[node]);
    JuiEngine *outer = jui_frame_call_open(engine);
    uint32_t written = part->value & sdk_value_slots;
    uint32_t slot = written - sdk_value_slot;
    engine->call_unheld = !holds(node, part->value, slot);
    engine->call_fixed = written != 0 && (part->value & sdk_value_open) == 0 && sdk_writes(node, slot) == 0;
    return outer;
}

void parts_constrain(JuiEngine *engine, uint32_t node, SdkSize max) {
    const SdkComponent *part = part_of(engine, node);
    if (part == 0 || part->constrain == 0) {
        return;
    }
    JuiEngine *outer = call_part(engine, node, part);
    part->constrain(node, max);
    jui_frame_call_close(outer);
}

static SdkSize placeholder(const JuiEngine *engine, uint32_t node, SdkSize max) {
    uint32_t row = engine->frame.row[node];
    uint32_t catalog = jui_component_catalog(&engine->tables, row);
    bool remote = catalog > jui_catalog_basic && catalog < jui_catalog_count;
    SdkSize hint = remote ? catalogs_hint(engine, catalog - jui_catalog_basic - 1, jui_component_kind(&engine->tables, row)) : 0;
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : jui_placeholder_width;
    width = sdk_width(hint) > 0 ? parts_min(sdk_width(hint), sdk_width(max)) : width;
    uint32_t height = sdk_height(hint) > 0 ? sdk_height(hint) : sdk_token(sdk_token_control_height);
    return sdk_size(width, height);
}

SdkSize parts_measure(JuiEngine *engine, uint32_t node, SdkSize max) {
    const SdkComponent *part = part_of(engine, node);
    if (part == 0) {
        return jui_frame_is_pane(&engine->frame, node) ? 0 : placeholder(engine, node, max);
    }
    JuiEngine *outer = call_part(engine, node, part);
    engine->frame.marks.values[node] = conv_low_u8(part->value);
    engine->frame.marks.asks[node] |= (engine->call_unheld ? jui_asks_free : 0) | ((part->value & sdk_value_form) != 0 ? jui_asks_form : 0) |
                                      ((part->value & sdk_value_pair) != 0 ? jui_asks_pair : 0);
    SdkSize measured = part->measure(node, max);
    jui_frame_call_close(outer);
    return measured;
}

bool parts_unbound(const JuiEngine *engine, uint32_t node) {
    return kind_of(engine, node) == jui_basic_kind_count && loaded_part(engine, node) == 0;
}

bool parts_keeps_name(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = kind_of(engine, node);
    return kind == jui_basic_video || kind == jui_basic_audio;
}

bool parts_paint(JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size) {
    const SdkComponent *part = part_of(engine, node);
    if (part == 0) {
        return false;
    }
    JuiEngine *outer = call_part(engine, node, part);
    if (engine->call_unheld) {
        diagnose_unheld(engine, node);
    }
    part->paint(node, point, size);
    jui_frame_call_close(outer);
    diagnose_painted(engine, node);
    return true;
}

static bool is_choice(const JuiEngine *engine, uint32_t node) {
    return page_basic_kind(engine, node) == jui_basic_choice_picker;
}

static bool refused_input(const JuiEngine *engine, uint32_t node, uint32_t kind) {
    uint32_t inputs = 1u << sdk_event_press | 1u << sdk_event_release | 1u << sdk_event_key | 1u << sdk_event_text | 1u << sdk_event_context |
                      1u << sdk_event_change;
    const JuiFrame *frame = &engine->frame;
    bool typed_into = parts_edits_text(frame, node) && (kind == sdk_event_press || is_choice(engine, node));
    bool closed = (engine->call_fixed && !typed_into) || jui_frame_disabled(frame, node);
    return closed && (inputs >> kind & 1) != 0;
}

static bool activates(uint32_t kind, uint32_t argument) {
    bool keyed = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    return keyed || (kind == sdk_event_release && argument != 0);
}

static bool tried_input(const JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    bool release_pick = kind == sdk_event_release && engine->press.part != 0 && is_choice(engine, node);
    return kind == sdk_event_press || kind == sdk_event_text || ((kind == sdk_event_key || release_pick) && activates(kind, argument));
}

static uint32_t refuse_input(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    if (tried_input(engine, node, kind, argument) && engine->call_fixed && !engine->call_unheld && !jui_frame_disabled(&engine->frame, node)) {
        diagnose_fixed(engine, node);
    }
    return 0;
}

static bool begins_late(JuiEngine *engine, uint32_t node, uint32_t kind) {
    if (engine->notices[engine->surface].said == jui_said_changed) {
        jui_frame_say(engine, jui_row_none, jui_said_nothing);
    }
    bool sends = kind == sdk_event_key || jui_component_event(&engine->tables, engine->frame.row[node]) != 0;
    return sends && jui_act_changed(engine, node);
}

static void acted(JuiEngine *engine, uint32_t node, uint32_t kind, bool acts) {
    if (engine->meant.unsent && engine->meant.act != jui_act_never) {
        ErrorPlace place = {records_code_invalid_action, engine->surface, jui_component_slot_id(&engine->tables, engine->frame.row[node])};
        bool told = parts_error(engine, place, notice_words(jui_said_changed));
        (void)told;
        engine->meant.told_at = engine->meant.time;
    }
    if (acts) {
        engine->meant.told = engine->meant.unsent ? engine->meant.place : parts_nowhere;
    }
    engine->meant.unsent = false;
    engine->meant.changed = false;
    if (kind == sdk_event_release || kind == sdk_event_key) {
        engine->meant.place = parts_nowhere;
    }
}

uint32_t parts_word(JuiEngine *engine, uint32_t node, bool held) {
    const SdkComponent *part = part_of(engine, node);
    if (part == 0 || part->event == 0) {
        return 0;
    }
    JuiEngine *outer = call_part(engine, node, part);
    uint32_t word = part->event(node, sdk_event_parts, held ? 1 : 0);
    jui_frame_call_close(outer);
    return word;
}

__attribute__((noinline, minsize)) bool parts_moved(JuiEngine *engine, uint32_t node, bool held) {
    const JuiMeant *meant = &engine->meant;
    uint32_t word = jui_frame_stands(&engine->frame, node, meant->place) ? parts_word(engine, node, held) : 0;
    return word != 0 && word != meant->parts;
}

static void key_effect(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t used) {
    if (used != 0 && kind == sdk_event_key && engine->activating) {
        jui_effect_start(engine, (JuiPlace){engine->frame.row[node], engine->frame.item[node]}, UINT32_MAX, false);
    }
}

static uint32_t deliver_event(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    uint32_t used = part_of(engine, node)->event(node, kind, argument);
    key_effect(engine, node, kind, used);
    return used;
}

static uint32_t judged_event(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    bool acts = activates(kind, argument);
    bool moved = (acts || kind == sdk_event_press) && parts_moved(engine, node, kind != sdk_event_key);
    engine->meant.changed = acts && (begins_late(engine, node, kind) || moved);
    bool refused = acts && moved && jui_act_refused(engine, node, true);
    uint32_t used = moved && kind != sdk_event_release ? 1 : deliver_event(engine, node, kind, refused ? 0 : argument);
    acted(engine, node, kind, acts);
    return used;
}

static void note_sent(JuiEngine *engine, uint32_t node, uint32_t sequence) {
    const JuiTables *tables = &engine->tables;
    uint32_t row = engine->frame.row[node];
    const JuiSentNow *now = &engine->sent_now;
    bool own = now->sequence == sequence && now->node == node && jui_component_event(tables, row) == now->slot + 1;
    if (!own || engine->writer.sequence != sequence + 1) {
        return;
    }
    JuiSent last = engine->sent;
    JuiSent *sent = &engine->sent;
    *sent = (JuiSent){engine->clock, sequence, engine->input_cause, engine->frame.item[node], jui_row_name(tables, row), 0, jui_act_hash(engine, node)};
    bool same = last.control.name == sent->control.name && last.item == sent->item && last.act == sent->act;
    uint32_t twin = last.twin != 0 ? last.twin : last.sequence;
    sent->twin = same && sent->time < last.time + jui_meant_again_us ? twin : 0;
}

static uint32_t noted_event(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    bool whole = engine->activating && kind == sdk_event_release && engine->press.part == 0 && parts_word(engine, node, false) == 0;
    uint32_t sequence = engine->writer.sequence;
    uint32_t used = judged_event(engine, node, kind, argument);
    if (whole) {
        note_sent(engine, node, sequence);
    }
    return used;
}

uint32_t parts_event(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    const SdkComponent *part = part_of(engine, node);
    if (part == 0 || part->event == 0) {
        return 0;
    }
    JuiEngine *outer = call_part(engine, node, part);
    if (refused_input(engine, node, kind)) {
        jui_frame_call_close(outer);
        return refuse_input(engine, node, kind, argument);
    }
    bool before = engine->activating;
    engine->activating = activates(kind, argument) && !engine->key_repeated;
    uint32_t used = noted_event(engine, node, kind, argument);
    engine->activating = before;
    jui_frame_call_close(outer);
    return used;
}

uint32_t parts_min(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static const char weight_name[] = "weight";

static bool named(JuiBytes text, const char *name) {
    size_t length = strlen(name);
    return text.length == length && memcmp(text.bytes, name, length) == 0;
}

uint32_t parts_catalog_named_raw(const uint8_t *bytes, uint32_t length) {
    return length == 0 || named((JuiBytes){bytes, length}, jui_basic_catalog_id) ? jui_catalog_basic : jui_catalog_count;
}

uint32_t parts_kind_named_raw(const uint8_t *bytes, uint32_t length) {
    JuiBytes name = {bytes, length};
    for (uint32_t kind = 0; kind < jui_basic_kind_count; kind++) {
        if (named(name, jui_basic_names_text + jui_basic_types[kind].name)) {
            return kind;
        }
    }
    return jui_basic_kind_count;
}

typedef struct {
    uint8_t kind;
    uint8_t slot;
    uint8_t value_count;
    const char *name;
    const char *values;
} Extension;

typedef struct {
    uint32_t slot;
    const char *values;
    uint32_t value_count;
} FoundProperty;

static const Extension extensions[] = {
    {jui_basic_list, parts_list_selection, 0, "juiSelection", 0},
    {jui_basic_list, parts_list_selection_mode, 2, "juiSelectionMode", "single\0multiple"},
    {jui_basic_button, parts_button_shortcut, 0, "juiShortcut", 0},
};

static bool extension_property(uint32_t kind, JuiBytes key, FoundProperty *out) {
    for (uint32_t i = 0; i < sizeof extensions / sizeof extensions[0]; i++) {
        if (extensions[i].kind == kind && named(key, extensions[i].name)) {
            *out = (FoundProperty){extensions[i].slot, extensions[i].values, extensions[i].value_count};
            return true;
        }
    }
    return false;
}

static bool parts_property(uint32_t kind, JuiBytes key, FoundProperty *out) {
    if (extension_property(kind, key, out)) {
        return true;
    }
    const JuiBasicType *type = kind < jui_basic_kind_count ? &jui_basic_types[kind] : 0;
    for (uint32_t i = 0; type != 0 && i < type->count; i++) {
        const JuiBasicProperty *property = &jui_basic_properties[type->first + i];
        if (named(key, jui_basic_names_text + property->name)) {
            *out = (FoundProperty){property->slot, jui_basic_names_text + property->values, property->value_count};
            return true;
        }
    }
    return false;
}

static const char accessibility_name[] = "@accessibility";

bool parts_accessibility_key_raw(const uint8_t *bytes, uint32_t length) {
    return named((JuiBytes){bytes, length}, accessibility_name);
}

uint32_t parts_slot_named_raw(uint32_t kind, const uint8_t *bytes, uint32_t length) {
    JuiBytes key = {bytes, length};
    FoundProperty property;
    if (parts_property(kind, key, &property)) {
        return property.slot;
    }
    return named(key, weight_name) ? sdk_slot_weight : sdk_slot_count;
}

uint32_t parts_enum_value(uint32_t kind, JuiBytes key, JuiBytes text) {
    FoundProperty property;
    if (!parts_property(kind, key, &property)) {
        return 0;
    }
    const char *word = property.values;
    for (uint32_t i = 0; i < property.value_count; i++) {
        if (named(text, word)) {
            return i + 1;
        }
        word += strlen(word) + 1;
    }
    return 0;
}

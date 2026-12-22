#include "context.h"

#include "core/frame/names.h"

#include <string.h>

static const uint8_t key_label[] = {'l', 'a', 'b', 'e', 'l'};
static const uint8_t key_description[] = {'d', 'e', 's', 'c', 'r', 'i', 'p', 't', 'i', 'o', 'n'};
static const uint8_t key_hidden[] = {'h', 'i', 'd', 'd', 'e', 'n'};
static const uint8_t key_live[] = {'l', 'i', 'v', 'e'};
static const uint8_t live_polite[] = {'p', 'o', 'l', 'i', 't', 'e'};
static const uint8_t live_assertive[] = {'a', 's', 's', 'e', 'r', 't', 'i', 'v', 'e'};
static const uint8_t name_joint[] = {',', ' '};

static JuiBytes bytes_of(const uint8_t *bytes, uint32_t length) {
    JuiBytes view = {bytes, length};
    return view;
}

static JuiValue object;
static JuiValue found;

static const JuiValue *member(JuiEngine *engine, JuiBytes key) {
    found = jui_expr_key(&engine->expr, &engine->data, object, key);
    return &found;
}

static JuiBytes member_text(JuiEngine *engine, JuiBytes key) {
    JuiBytes text = {0, 0};
    const JuiValue *value = member(engine, key);
    if (value->type == jui_type_absent || jui_expr_text(&engine->expr, *value, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

static bool same(JuiBytes text, const uint8_t *bytes, uint32_t length) {
    return text.length == length && memcmp(text.bytes, bytes, length) == 0;
}

static uint32_t live_flags(JuiEngine *engine) {
    JuiBytes live = member_text(engine, bytes_of(key_live, sizeof key_live));
    if (same(live, live_assertive, sizeof live_assertive)) {
        return sdk_a11y_live_assertive;
    }
    return same(live, live_polite, sizeof live_polite) ? sdk_a11y_live_polite : 0;
}

static JuiA11y *entry_for(JuiFrame *frame, uint32_t node, bool labelled) {
    for (uint32_t i = frame->a11y_count; i > 0; i--) {
        if (frame->a11y[i - 1].node == node) {
            return &frame->a11y[i - 1];
        }
    }
    if (labelled) {
        sdk_a11y(node, sdk_role_group, sdk_slot_count);
    }
    bool added = labelled && frame->a11y_count > 0 && frame->a11y[frame->a11y_count - 1].node == node;
    return added ? &frame->a11y[frame->a11y_count - 1] : 0;
}

static void describe(JuiFrame *frame, uint32_t node, JuiBytes text) {
    if (text.length == 0) {
        return;
    }
    if (frame->description_count >= jui_description_cap) {
        frame->refused++;
        context_mark_shortened(node);
        return;
    }
    JuiDescription *description = &frame->descriptions[frame->description_count];
    description->node = node;
    description->offset = context_keep_text(text);
    description->length = frame->text_used - description->offset;
    if (description->length < text.length) {
        context_mark_shortened(node);
    }
    frame->description_count++;
}

static void modal_dialog(JuiFrame *frame, uint32_t node) {
    uint32_t overlay = jui_frame_overlay_of(frame, node);
    bool modal = overlay < jui_overlay_cap && frame->overlays[overlay].layer == sdk_overlay_modal && frame->overlays[overlay].children == 0;
    JuiA11y *entry = modal ? entry_for(frame, node, true) : 0;
    if (entry != 0 && entry->role == sdk_role_group) {
        entry->role = sdk_role_dialog;
    }
}

static void apply_label(JuiFrame *frame, JuiA11y *entry, JuiBytes label, bool keep_name) {
    uint32_t wanted = label.length;
    uint32_t offset = context_keep_text(label);
    JuiBytes given = keep_name ? jui_frame_name(context_engine(), entry->node, entry->text_offset, entry->text_length) : (JuiBytes){0, 0};
    if (given.length > 0) {
        wanted += sizeof name_joint + given.length;
        (void)context_keep_text(bytes_of(name_joint, sizeof name_joint));
        (void)context_keep_text(given);
    }
    entry->text_offset = offset;
    entry->text_length = frame->text_used - offset;
    entry->flags |= entry->text_length < wanted ? sdk_a11y_shortened : 0;
}

void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name) {
    modal_dialog(&engine->frame, node);
    object = context_slot_value(node, jui_field_accessibility);
    if (object.type != jui_type_object) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    JuiBytes label = member_text(engine, bytes_of(key_label, sizeof key_label));
    JuiA11y *entry = entry_for(frame, node, label.length > 0);
    if (entry != 0 && label.length > 0) {
        apply_label(frame, entry, label, keep_name);
    }
}

void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node) {
    object = context_slot_value(node, jui_field_accessibility);
    if (object.type != jui_type_object) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    JuiA11y *entry = entry_for(frame, node, false);
    bool hidden = jui_expr_truthy(*member(engine, bytes_of(key_hidden, sizeof key_hidden)));
    if (entry != 0) {
        entry->flags |= live_flags(engine) | (hidden ? sdk_a11y_hidden : 0);
    }
    describe(frame, node, member_text(engine, bytes_of(key_description, sizeof key_description)));
}

static JuiNameFrom *mark_for(JuiMarks *marks, uint32_t node) {
    for (uint32_t i = marks->name_count; i > 0; i--) {
        if (marks->names[i - 1].node == node) {
            return &marks->names[i - 1];
        }
    }
    if (marks->name_count >= jui_name_cap) {
        return 0;
    }
    JuiNameFrom *added = &marks->names[marks->name_count];
    JuiNameFrom none = {node, node, sdk_slot_count, 0, node, sdk_slot_count};
    *added = none;
    marks->name_count++;
    return added;
}

void sdk_a11y_name_from(SdkNode node, SdkNode source, uint32_t slot) {
    if (!context_node(node) || !context_node(source)) {
        return;
    }
    JuiNameFrom *mark = mark_for(&context_engine()->frame.marks, node);
    if (mark == 0) {
        context_engine()->frame.refused++;
        return;
    }
    mark->source = source;
    mark->slot = slot;
}

void sdk_a11y_hint(SdkNode node, uint32_t flags, SdkNode source, uint32_t slot) {
    if (!context_node(node) || !context_node(source)) {
        return;
    }
    JuiNameFrom *mark = mark_for(&context_engine()->frame.marks, node);
    if (mark == 0) {
        context_engine()->frame.refused++;
        return;
    }
    mark->flags = flags;
    mark->hint_source = source;
    mark->hint_slot = slot;
}

static const JuiNameFrom *hint_of(const JuiMarks *marks, uint32_t node) {
    for (uint32_t i = 0; i < marks->name_count; i++) {
        if (marks->names[i].node == node) {
            return &marks->names[i];
        }
    }
    return 0;
}

bool jui_frame_hinted_invalid(const JuiFrame *frame, uint32_t node) {
    const JuiNameFrom *mark = hint_of(&frame->marks, node);
    return mark != 0 && (mark->flags & sdk_a11y_invalid) != 0;
}

void jui_frame_hint(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    const JuiNameFrom *mark = hint_of(&frame->marks, node);
    JuiA11y *entry = mark != 0 ? entry_for(frame, node, false) : 0;
    if (entry != 0) {
        entry->flags |= mark->flags;
        describe(frame, node, mark->hint_slot != sdk_slot_count ? context_text(mark->hint_source, mark->hint_slot) : (JuiBytes){0, 0});
    }
}

JuiBytes context_name_from(uint32_t node) {
    const JuiMarks *marks = &context_engine()->frame.marks;
    for (uint32_t i = marks->name_count; i > 0; i--) {
        if (marks->names[i - 1].node == node && marks->names[i - 1].slot != sdk_slot_count) {
            return context_text(marks->names[i - 1].source, marks->names[i - 1].slot);
        }
    }
    JuiBytes none = {0, 0};
    return none;
}

void sdk_a11y_child_state(SdkNode child, uint32_t flags) {
    if (!context_node(child)) {
        return;
    }
    JuiMarks *marks = &context_engine()->frame.marks;
    if (marks->child_state_count >= jui_child_state_cap) {
        context_engine()->frame.refused++;
        return;
    }
    JuiChildState state = {child, flags};
    marks->child_states[marks->child_state_count] = state;
    marks->child_state_count++;
}

uint32_t context_child_flags(uint32_t node) {
    const JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t flags = 0;
    for (uint32_t i = 0; i < marks->child_state_count; i++) {
        flags |= marks->child_states[i].node == node ? marks->child_states[i].flags : 0;
    }
    return flags;
}

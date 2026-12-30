#include "context.h"

#include "core/frame/refuse.h"
#include "core/frame/names.h"

static uint32_t live_flags(JuiEngine *engine, const JuiValue *object) {
    JuiBytes live = context_member_text(engine, object, "live");
    if (jui_bytes_is(live, "assertive")) {
        return sdk_a11y_live_assertive;
    }
    return jui_bytes_is(live, "polite") ? sdk_a11y_live_polite : 0;
}

void context_describe_raw(uint32_t node, const uint8_t *bytes, uint32_t length, bool keep_empty) {
    if (length == 0 && !keep_empty) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->description_count >= jui_description_cap) {
        jui_frame_refuse(frame, jui_limit_descriptions, jui_description_cap, node);
        context_mark_shortened(node);
        return;
    }
    JuiDescription *description = &frame->descriptions[frame->description_count];
    description->node = node;
    description->offset = context_keep_text_raw(bytes, length);
    description->length = frame->text_used - description->offset;
    if (description->length < length) {
        context_mark_shortened(node);
    }
    frame->description_count++;
}

static void modal_dialog(JuiFrame *frame, uint32_t node) {
    uint32_t overlay = jui_frame_overlay_of(frame, node);
    bool modal = overlay < jui_overlay_cap && frame->overlays[overlay].layer == sdk_overlay_modal;
    JuiA11y *entry = modal ? context_a11y_entry(frame, node, true) : 0;
    if (entry != 0 && entry->role == sdk_role_group) {
        entry->role = sdk_role_dialog;
    }
}

static void apply_label(JuiFrame *frame, JuiA11y *entry, JuiBytes label, bool keep_name) {
    uint32_t wanted = label.length;
    uint32_t offset = context_keep_text(label);
    JuiBytes given = keep_name ? jui_frame_name(context_engine(), entry->node, entry->text_offset, entry->text_length) : (JuiBytes){0, 0};
    if (given.length > 0) {
        JuiBytes joint = jui_bytes_of(", ");
        wanted += joint.length + given.length;
        (void)context_keep_text(joint);
        (void)context_keep_text(given);
    }
    entry->text_offset = offset;
    entry->text_length = frame->text_used - offset;
    entry->flags |= entry->text_length < wanted ? sdk_a11y_shortened : 0;
}

static bool holds_focus(const JuiEngine *engine, uint32_t node) {
    const JuiFocus *focus = &engine->focus;
    return focus->keyboard == jui_focus_opened && focus->row == engine->frame.row[node] && focus->item == engine->frame.item[node];
}

void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name) {
    modal_dialog(&engine->frame, node);
    if (holds_focus(engine, node)) {
        (void)context_a11y_entry(&engine->frame, node, true);
    }
    JuiValue object;
    context_slot_value(node, jui_field_accessibility, &object);
    if (object.type != jui_type_object) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    JuiBytes label = context_member_text(engine, &object, "label");
    JuiA11y *entry = context_a11y_entry(frame, node, label.length > 0);
    if (entry != 0 && label.length > 0) {
        apply_label(frame, entry, label, keep_name);
    }
}

void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node) {
    JuiValue object;
    context_slot_value(node, jui_field_accessibility, &object);
    if (object.type != jui_type_object) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    JuiA11y *entry = context_a11y_entry(frame, node, false);
    JuiValue hidden_value;
    context_member(engine, &object, "hidden", &hidden_value);
    bool hidden = jui_expr_truthy_raw(&hidden_value);
    if (entry != 0) {
        entry->flags |= live_flags(engine, &object) | (hidden ? sdk_a11y_hidden : 0);
    }
    context_describe(node, context_member_text(engine, &object, "description"), false);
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
    JuiNameFrom none = {node, node, sdk_slot_count, 0, node, sdk_slot_count, 0, 0};
    *added = none;
    marks->name_count++;
    return added;
}

static void refuse_hint(JuiFrame *frame, SdkNode node, SdkNode source, uint32_t slot) {
    if (slot != sdk_ref_scratch && node > 0 && source == frame->parent[node]) {
        frame->marks.asks[node] |= jui_asks_hinted;
    }
    jui_frame_refuse(frame, jui_limit_names, jui_name_cap, node);
}

void sdk_a11y_name_from(SdkNode node, SdkNode source, uint32_t slot) {
    if (!context_node(node) || !context_node(source)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiNameFrom *mark = mark_for(&frame->marks, node);
    if (mark == 0) {
        refuse_hint(frame, node, source, slot);
        return;
    }
    mark->source = source;
    mark->slot = slot;
}

void sdk_a11y_hint(SdkNode node, uint32_t flags, SdkNode source, uint32_t slot) {
    if (!context_node(node) || !context_node(source)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiNameFrom *mark = mark_for(&frame->marks, node);
    if (mark == 0) {
        refuse_hint(frame, node, source, slot);
        return;
    }
    if (slot == sdk_ref_scratch) {
        JuiBytes scratch = context_text(source, slot);
        mark->format_offset = context_keep_text(scratch);
        mark->format_length = frame->text_used - mark->format_offset;
        return;
    }
    mark->flags = flags;
    mark->hint_source = source;
    mark->hint_slot = slot;
}

static void append_hint_format(JuiFrame *frame, JuiDescription *description, JuiBytes joint, JuiBytes format) {
    uint32_t saved = frame->text_used;
    uint32_t joint_at = context_keep_text(joint);
    uint32_t format_at = frame->text_used == joint_at + joint.length ? context_keep_text(format) : saved;
    if (frame->text_used == format_at + format.length) {
        description->length += joint.length + format.length;
        return;
    }
    frame->text_used = saved;
    context_mark_shortened(description->node);
}

static void describe_hint(JuiFrame *frame, uint32_t node, const JuiNameFrom *mark) {
    JuiBytes hint = mark->hint_slot != sdk_slot_count ? context_text(mark->hint_source, mark->hint_slot) : (JuiBytes){0, 0};
    JuiBytes format = {frame->text + mark->format_offset, mark->format_length};
    if (hint.length == 0) {
        context_describe(node, format, false);
        return;
    }
    uint32_t before = frame->description_count;
    context_describe(node, hint, false);
    if (frame->description_count != before && format.length > 0) {
        uint8_t last = hint.bytes[hint.length - 1];
        JuiBytes joint = jui_bytes_of(last == '.' || last == '!' || last == '?' || last == ':' ? " " : ". ");
        append_hint_format(frame, &frame->descriptions[before], joint, format);
    }
}

__attribute__((noinline)) static const JuiNameFrom *hint_of(const JuiMarks *marks, uint32_t node) {
    for (uint32_t i = 0; i < marks->name_count; i++) {
        if (marks->names[i].node == node) {
            return &marks->names[i];
        }
    }
    return 0;
}

uint32_t jui_frame_hinted_by(const JuiFrame *frame, uint32_t node) {
    const JuiNameFrom *mark = hint_of(&frame->marks, node);
    if (mark != 0) {
        return mark->hint_source;
    }
    bool hinted = node < jui_frame_node_cap && (frame->marks.asks[node] & jui_asks_hinted) != 0 && frame->parent[node] < frame->nodes;
    return hinted ? frame->parent[node] : node;
}

bool jui_frame_hinted_invalid(const JuiFrame *frame, uint32_t node) {
    const JuiNameFrom *mark = hint_of(&frame->marks, node);
    return mark != 0 && (mark->flags & sdk_a11y_invalid) != 0;
}

void jui_frame_hint(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    const JuiNameFrom *mark = hint_of(&frame->marks, node);
    JuiA11y *entry = mark != 0 ? context_a11y_entry(frame, node, false) : 0;
    if (entry != 0) {
        entry->flags |= mark->flags;
        describe_hint(frame, node, mark);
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
        jui_frame_refuse(&context_engine()->frame, jui_limit_elements, jui_child_state_cap, child);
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

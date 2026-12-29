#include "context.h"

#include "core/frame/panels.h"
#include "core/frame/refuse.h"

_Static_assert(sdk_slot_count <= context_flag_emptied, "the slots' flags end below the flags of the checks");

static JuiBytes result_text(const JuiValue *result, const char *key) {
    JuiEngine *engine = context_engine();
    JuiBytes text = {0, 0};
    if (result->type != jui_type_object && result->type != jui_type_node) {
        return text;
    }
    JuiBytes field = jui_bytes_of(key);
    JuiValue value;
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_key_raw(&store, result, &field, &value);
    if (value.type == jui_type_absent || jui_expr_text_raw(&engine->expr, &value, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

static uint32_t severity_of(const JuiValue *result) {
    JuiBytes word = result_text(result, "severity");
    if (jui_bytes_is(word, "warning")) {
        return jui_severity_warning;
    }
    return jui_bytes_is(word, "info") ? jui_severity_info : jui_severity_error;
}

static JuiBytes message_of(SdkNode node, uint32_t slot, uint32_t index, const JuiValue *result) {
    JuiBytes own = result_text(result, "message");
    JuiBytes rule = context_text(node, sdk_option(slot, index, sdk_option_message));
    bool bound = result->type == jui_type_node && own.length > 0;
    return bound || rule.length == 0 ? own : rule;
}

static bool noted(SdkNode node) {
    const JuiMarks *marks = &context_engine()->frame.marks;
    for (uint32_t i = 0; i < marks->check_count; i++) {
        if (marks->checks[i].node == node) {
            return true;
        }
    }
    return false;
}

static void note(SdkNode node, uint32_t severity, JuiBytes message) {
    JuiFrame *frame = &context_engine()->frame;
    if (frame->marks.check_count >= jui_check_note_cap) {
        jui_frame_refuse(frame, jui_limit_messages, jui_check_note_cap, node);
        return;
    }
    JuiCheckNote *entry = &frame->marks.checks[frame->marks.check_count];
    entry->node = node;
    entry->severity = severity;
    entry->offset = context_keep_text(message);
    entry->length = frame->text_used - entry->offset;
    frame->marks.check_count++;
}

static bool passes(const JuiValue *result) {
    const JuiEngine *engine = context_engine();
    return jui_eval_boolean_raw(&engine->expr, &engine->data, result);
}

bool jui_frame_passes(uint32_t node, uint32_t slot) {
    JuiValue value;
    context_eval(node, slot, &value);
    return passes(&value);
}

bool context_empty(uint32_t node, uint32_t slot, bool number_counts) {
    const JuiEngine *engine = context_engine();
    JuiValue value;
    context_eval(node, slot, &value);
    if (number_counts && value.type == jui_type_number) {
        return false;
    }
    if (value.type == jui_type_string) {
        return value.text.length == 0;
    }
    return !jui_eval_boolean_raw(&engine->expr, &engine->data, &value) && jui_expr_length_raw(&engine->data, &value) == 0;
}

bool context_in_hand(uint32_t node) {
    return sdk_focused(node) != 0 || context_engine()->press.active;
}

bool context_quiet(uint32_t node, bool empty) {
    JuiEngine *engine = context_engine();
    uint32_t flags = context_local_flags(node);
    bool focused = sdk_focused(node) != 0;
    bool early = (focused || engine->press.active) && (flags >> context_flag_wrong & 1) == 0;
    bool quiet = early || (empty && (flags >> context_flag_emptied & 1) == 0);
    if (!empty) {
        context_set_local_flags(node, 1u << context_flag_emptied, false);
    }
    if (early && focused) {
        context_set_local_flags(node, 1u << context_flag_hushed, true);
    }
    if (quiet) {
        engine->frame.marks.asks[node] |= jui_asks_quiet;
    }
    return quiet;
}

__attribute__((minsize)) uint32_t sdk_quiet(SdkNode node, uint32_t slot) {
    return context_node(node) && context_quiet(node, context_empty(node, slot, false)) ? 1 : 0;
}

uint32_t sdk_changed(SdkNode node) {
    return context_node(node) && (context_local_flags(node) & context_changed_flags) != 0 ? 1 : 0;
}

static uint32_t check_one(SdkNode node, uint32_t slot, uint32_t index, bool known) {
    JuiValue result;
    context_eval(node, sdk_option(slot, index, sdk_option_condition), &result);
    if (passes(&result)) {
        return 0;
    }
    uint32_t severity = severity_of(&result);
    if (!known) {
        note(node, severity, message_of(node, slot, index, &result));
    }
    return severity == jui_severity_error ? index + 1 : 0;
}

uint32_t sdk_check_failed(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return 0;
    }
    bool known = noted(node);
    uint32_t failed = 0;
    uint32_t count = sdk_option_count(node, slot);
    for (uint32_t i = 0; i < count && !(known && failed != 0); i++) {
        uint32_t hit = check_one(node, slot, i, known);
        failed = failed == 0 ? hit : failed;
    }
    return failed;
}

static const JuiCheckNote *error_note(SdkNode node, uint32_t index) {
    const JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t seen = 0;
    for (uint32_t i = 0; context_node(node) && i < marks->check_count; i++) {
        bool mine = marks->checks[i].node == node && marks->checks[i].severity == jui_severity_error;
        if (mine && seen == index) {
            return &marks->checks[i];
        }
        seen += mine ? 1 : 0;
    }
    return 0;
}

uint32_t sdk_check_notes(SdkNode node) {
    uint32_t count = 0;
    while (error_note(node, count) != 0) {
        count++;
    }
    return count;
}

uint32_t sdk_check_note(SdkNode node, uint32_t index) {
    const JuiCheckNote *note = error_note(node, index);
    const JuiFrame *frame = &context_engine()->frame;
    bool room = note != 0;
    for (uint32_t i = 0; room && i < note->length; i++) {
        room = sdk_scratch_put(frame->text[note->offset + i]) != 0;
    }
    return note != 0 ? 1 : 0;
}

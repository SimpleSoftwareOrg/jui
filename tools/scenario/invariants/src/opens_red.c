#include "pass.h"

static bool holds_nothing(const JuiFrame *frame, const JuiA11y *entry) {
    bool zero = entry->value_length == 1 && frame->text[entry->value_offset] == '0';
    switch (entry->role) {
    case sdk_role_textbox:
    case sdk_role_combobox:
    case sdk_role_date_time: return entry->value_length == 0;
    case sdk_role_checkbox:
    case sdk_role_switch: return (entry->flags & (sdk_a11y_checked | sdk_a11y_mixed)) == 0;
    case sdk_role_slider: return zero;
    default: return false;
    }
}

void rule_opens_red(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; !pass->checks->timeline.touched && i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool wrong = (entry->flags & sdk_a11y_invalid) != 0 && !jui_frame_hinted_invalid(frame, entry->node);
        if (wrong && holds_nothing(frame, entry)) {
            pass_found(pass, "opens_red", entry->node, entry->role);
        }
    }
}

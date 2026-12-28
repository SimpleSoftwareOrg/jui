#include "pass.h"

static bool needs_name(uint32_t role) {
    static const uint32_t roles[] = {sdk_role_button, sdk_role_checkbox, sdk_role_textbox, sdk_role_link,  sdk_role_tab,
                                     sdk_role_menuitem, sdk_role_radio, sdk_role_switch, sdk_role_slider, sdk_role_image,
                                     sdk_role_dialog};
    for (uint32_t i = 0; i < sizeof roles / sizeof roles[0]; i++) {
        if (roles[i] == role) {
            return true;
        }
    }
    return false;
}

static bool row_needs_name(uint32_t role) {
    return needs_name(role) || role == sdk_role_option || role == sdk_role_treeitem;
}

static bool takes_focus(const JuiFrame *frame, const JuiA11y *entry) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].node == entry->node) {
            return true;
        }
    }
    return false;
}

static bool named_by_content(uint32_t role) {
    return role == sdk_role_button || role == sdk_role_tab || role == sdk_role_menuitem || role == sdk_role_link;
}

static bool described(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->description_count; i++) {
        if (frame->descriptions[i].node == node && frame->descriptions[i].length > 0) {
            return true;
        }
    }
    return false;
}

static bool shown_entry(const JuiFrame *frame, const JuiA11y *entry) {
    return pass_node(frame, entry->node) && (entry->flags & sdk_a11y_hidden) == 0 && !jui_frame_hidden(frame, entry->node);
}

static bool content_text(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool inner = entry->node != node && shown_entry(frame, entry) && jui_frame_within(frame, entry->node, node);
        if (inner && entry->text_length > 0) {
            return true;
        }
    }
    return false;
}

static bool named(const JuiFrame *frame, const JuiA11y *entry) {
    if (entry->text_length > 0 || described(frame, entry->node)) {
        return true;
    }
    return named_by_content(entry->role) && content_text(frame, entry->node);
}

static void row_names(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        bool shown = pass_node(frame, entry->node) && !jui_frame_hidden(frame, entry->node);
        if (row_needs_name(entry->role) && shown && entry->text_length == 0) {
            pass_found(pass, "accessible_name", entry->node, entry->role);
        }
    }
}

void rule_names(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if ((needs_name(entry->role) || takes_focus(frame, entry)) && shown_entry(frame, entry) && !named(frame, entry)) {
            pass_found(pass, "accessible_name", entry->node, entry->role);
        }
    }
    row_names(pass);
}

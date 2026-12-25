#include <string.h>

#include "pass.h"

void invariants_start(Invariants *checks, uint32_t options) {
    memset(checks, 0, sizeof *checks);
    checks->options = options;
    checks->focus_row = jui_row_none;
    checks->focus_item = jui_row_none;
}

static bool moves_focus(uint32_t code) {
    static const uint32_t named[] = {records_named_tab, records_named_arrow_left, records_named_arrow_right, records_named_arrow_up,
                                     records_named_arrow_down, records_named_home, records_named_end, records_named_page_up,
                                     records_named_page_down};
    for (uint32_t i = 0; i < sizeof named / sizeof named[0]; i++) {
        if (code == records_key_named_base + named[i]) {
            return true;
        }
    }
    return false;
}

void invariants_note(Invariants *checks, JuiBytes record) {
    RecordsHeader header;
    if (record.length < sizeof header) {
        return;
    }
    memcpy(&header, record.bytes, sizeof header);
    checks->cause = header.sequence;
    timeline_note(&checks->timeline, record);
    if (header.kind == records_kind_key && record.length >= sizeof(RecordsKey)) {
        RecordsKey key;
        memcpy(&key, record.bytes, sizeof key);
        checks->focus_moved |= key.phase == records_key_down && moves_focus(key.code);
        checks->edited |= key.phase == records_key_down;
    }
    checks->edited |= header.kind == records_kind_text;
    if (header.kind == records_kind_a11y_action && record.length >= sizeof(RecordsA11yAction)) {
        RecordsA11yAction action;
        memcpy(&action, record.bytes, sizeof action);
        checks->focus_moved |= action.action == records_a11y_focus;
    }
}

static bool seen_before(Invariants *checks, const InvariantFound *found) {
    for (uint32_t i = 0; i < checks->seen_count; i++) {
        const InvariantFound *old = &checks->seen[i];
        if (strcmp(old->rule, found->rule) == 0 && old->slot == found->slot && old->item == found->item) {
            return true;
        }
    }
    if (checks->seen_count < invariant_seen_cap) {
        checks->seen[checks->seen_count++] = *found;
    }
    return checks->seen_count >= invariant_seen_cap;
}

void pass_found(const Pass *pass, const char *rule, uint32_t node, uint32_t detail) {
    uint32_t row = pass_node(pass->frame, node) ? pass->frame->row[node] : jui_row_none;
    pass_found_at(pass, rule, (PassInstance){row, pass_node(pass->frame, node) ? pass->frame->item[node] : jui_row_none}, detail);
}

static uint32_t place_of(const JuiFrame *frame, PassInstance instance) {
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->row[node] == instance.row && frame->item[node] == instance.item) {
            return invariant_place(frame, node);
        }
    }
    return instance.item;
}

void pass_found_at(const Pass *pass, const char *rule, PassInstance instance, uint32_t detail) {
    Invariants *checks = pass->checks;
    uint32_t slot = instance.row != jui_row_none ? jui_component_slot_id(&pass->engine->tables, instance.row) : jui_row_none;
    InvariantFound found = {rule, slot, place_of(pass->frame, instance), detail};
    if (checks->found_count < invariant_found_cap && !seen_before(checks, &found)) {
        checks->found[checks->found_count++] = found;
    }
}

void invariants_before_frame(Invariants *checks, const JuiEngine *engine) {
    checks->counting = true;
    checks->builds = engine->builds;
}

uint32_t invariants_frame(Invariants *checks, JuiEngine *engine) {
    Pass pass = {checks, engine, &engine->frame};
    checks->frames++;
    checks->found_count = 0;
    rule_states(&pass);
    rule_choice(&pass);
    rule_editor(&pass);
    rule_reach(&pass);
    rule_names(&pass);
    rule_opens_red(&pass);
    rule_boxes(&pass);
    rule_focus_tree(&pass);
    rule_focus_shown(&pass);
    rule_overlap(&pass);
    rule_donut(&pass);
    rule_centred(&pass);
    rule_fixed(&pass);
    rule_anchor(&pass);
    rule_form_label(&pass);
    rule_page_space(&pass);
    rule_inside(&pass);
    rule_lifted(&pass);
    rule_icons(&pass);
    rule_targets(&pass);
    rule_reached(&pass);
    rule_thumb(&pass);
    rule_under_bar(&pass);
    rule_overlay(&pass);
    rule_reachable(&pass);
    rule_scrolls(&pass);
    rule_refused(&pass);
    rule_layouts(&pass);
    rule_timeline(&pass);
    rule_told(&pass);
    rule_row_once(&pass);
    checks->counting = false;
    checks->focus_moved = false;
    checks->edited = false;
    checks->focus_row = engine->focus.row;
    checks->focus_item = engine->focus.item;
    return checks->found_count;
}

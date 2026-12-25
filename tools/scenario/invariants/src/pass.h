#ifndef JUI_TOOLS_SCENARIO_INVARIANTS_SRC_PASS_H
#define JUI_TOOLS_SCENARIO_INVARIANTS_SRC_PASS_H

#include "tools/scenario/invariants/invariants.h"

enum {
    pass_keys_cap = 16
};

typedef struct {
    Invariants *checks;
    JuiEngine *engine;
    const JuiFrame *frame;
} Pass;

typedef struct {
    uint32_t row;
    uint32_t item;
} PassInstance;

typedef struct {
    uint32_t nodes[pass_keys_cap];
    uint32_t count;
} PassKeys;

void pass_found(const Pass *pass, const char *rule, uint32_t node, uint32_t detail);
void pass_found_at(const Pass *pass, const char *rule, PassInstance instance, uint32_t detail);
bool pass_node(const JuiFrame *frame, uint32_t node);
JuiRect pass_node_rect(const JuiFrame *frame, uint32_t node);
JuiRect pass_shown(const JuiFrame *frame, uint32_t node, JuiRect rect);
JuiRect pass_outer(const JuiFrame *frame, uint32_t node, JuiRect rect);
JuiRect pass_seen(const JuiFrame *frame, uint32_t node, JuiRect shown);
JuiRect pass_viewport(const JuiEngine *engine);
bool pass_meets(JuiRect one, JuiRect two);
JuiRect pass_common(JuiRect one, JuiRect two);
bool pass_holds(JuiRect outer, JuiRect inner);
bool pass_clip(const JuiFrame *frame, uint32_t node, JuiRect *clip);
uint32_t pass_box(const JuiDraw *draw);
uint32_t pass_variant(const JuiDraw *draw);
bool pass_target(const JuiFrame *frame, uint32_t node);
uint32_t pass_focused(const JuiEngine *engine);
void pass_keep(PassKeys *keys, const JuiFrame *frame, uint32_t node);
bool pass_whole(const Pass *pass, const JuiTarget *target, JuiRect *shown);
bool pass_encloses(const JuiFrame *frame, uint32_t outer, uint32_t node);
bool pass_moves(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node);

void rule_states(const Pass *pass);
void rule_choice(const Pass *pass);
void rule_editor(const Pass *pass);
void rule_reach(const Pass *pass);
void rule_names(const Pass *pass);
void rule_opens_red(const Pass *pass);
void rule_boxes(const Pass *pass);
void rule_focus_shown(const Pass *pass);
void rule_focus_tree(const Pass *pass);
bool pass_words(const JuiDraw *draw);
JuiRect pass_text_seen(const JuiFrame *frame, const JuiDraw *text);
uint32_t pass_leading(const JuiDraw *draw);
void rule_overlap(const Pass *pass);
void rule_donut(const Pass *pass);
void rule_centred(const Pass *pass);
void rule_fixed(const Pass *pass);
void rule_anchor(const Pass *pass);
void rule_form_label(const Pass *pass);
void rule_page_space(const Pass *pass);
void rule_inside(const Pass *pass);
void rule_lifted(const Pass *pass);
void rule_icons(const Pass *pass);
void rule_targets(const Pass *pass);
void rule_reached(const Pass *pass);
void rule_thumb(const Pass *pass);
void rule_under_bar(const Pass *pass);
void rule_overlay(const Pass *pass);
void rule_reachable(const Pass *pass);
void rule_scrolls(const Pass *pass);
void rule_refused(const Pass *pass);
void rule_layouts(const Pass *pass);
void rule_timeline(const Pass *pass);
void rule_told(const Pass *pass);
bool pass_shortens(JuiBytes told, JuiBytes words);
void rule_row_once(const Pass *pass);
void timeline_states(const Pass *pass);
void timeline_scopes(const Pass *pass);
void timeline_note(InvariantTimeline *timeline, JuiBytes record);
uint64_t timeline_data_hash(const JuiData *data);
bool timeline_wake_only_clock(JuiEngine *engine, uint64_t data);

#endif

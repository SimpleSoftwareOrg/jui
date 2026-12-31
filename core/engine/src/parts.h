#ifndef JUI_CORE_ENGINE_SRC_PARTS_H
#define JUI_CORE_ENGINE_SRC_PARTS_H

#ifdef JUI_FRAME_COST
#define JUI_ORDER_RANK_BITS 14
#define JUI_ORDER_INDEX_BITS 13
#else
#define JUI_ORDER_RANK_BITS 11
#define JUI_ORDER_INDEX_BITS 8
#endif

#include "core/engine/engine.h"

enum {
    parts_list_selection = 5,
    parts_list_selection_mode = 6,
    parts_mode_multiple = 2,
    parts_button_shortcut = 5
};

void parts_constrain(JuiEngine *engine, uint32_t node, SdkSize max);
SdkSize parts_measure(JuiEngine *engine, uint32_t node, SdkSize max);
bool parts_paint(JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size);
uint32_t parts_word(JuiEngine *engine, uint32_t node, bool held);
bool parts_moved(JuiEngine *engine, uint32_t node, bool held);
uint32_t parts_event(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument);
uint32_t parts_min(uint32_t first, uint32_t second);
uint32_t parts_scrolls(const JuiEngine *engine, uint32_t node);
bool pane_paint(JuiEngine *engine, uint32_t node);
bool parts_unbound(const JuiEngine *engine, uint32_t node);
bool parts_keeps_name(const JuiEngine *engine, uint32_t node);
void input_press_frame(JuiEngine *engine);
void gutters_recall(JuiFrame *frame);
bool gutters_hold(JuiFrame *frame, uint32_t node, uint32_t height);
void gutters_note(JuiFrame *frame, uint32_t node, uint32_t height);

typedef struct {
    uint32_t kind;
    JuiBytes key;
    uint32_t value;
    double number;
    JuiBytes text;
} PropertyInput;

uint32_t parts_catalog_named_raw(const uint8_t *bytes, uint32_t length);
SdkSize catalogs_hint(const JuiEngine *engine, uint32_t slot, uint32_t kind);
JuiApplyStatus catalogs_announce(JuiEngine *engine, const RecordsCatalog *record);
void catalogs_reset(JuiEngine *engine);
uint32_t parts_kind_named_raw(const uint8_t *bytes, uint32_t length);
uint32_t parts_slot_named_raw(uint32_t kind, const uint8_t *bytes, uint32_t length);
JuiBytes parts_property_program(JuiEngine *engine, const PropertyInput *input);
bool parts_attribute_record_raw(const uint8_t *bytes, uint32_t length);
JuiBytes parts_attribute_program(JuiEngine *engine, JuiBytes existing, const PropertyInput *input);
JuiApplyStatus convert_input(JuiEngine *engine, const void *view, uint32_t kind);
uint32_t parts_enum_value(uint32_t kind, JuiBytes key, JuiBytes text);
bool build_nodes(JuiEngine *engine, bool only_if_it_fits);
void build_reset(JuiFrame *frame);
void build_frame(JuiEngine *engine);
typedef struct {
    uint32_t list;
    uint32_t axis;
    uint32_t first;
    uint32_t last;
    uint32_t index;
    uint32_t last_index;
    uint32_t total;
} PartsBuilt;

void parts_built(const JuiEngine *engine, uint32_t list, uint32_t axis, PartsBuilt *built);
void anchor_slide(JuiEngine *engine, uint32_t node, uint32_t offset);
void anchor_hold(JuiEngine *engine);
void anchor_top(JuiEngine *engine, uint32_t node);
void turn_keep(JuiEngine *engine, bool anew);
void anchor_shift(JuiEngine *engine, uint32_t node, int64_t delta);
void hold_keep(JuiEngine *engine, bool due);
bool hold_settle(JuiEngine *engine);
bool turn_settle(JuiEngine *engine, const JuiScroll *scroll);
bool layout_unsettled(JuiEngine *engine, bool final);
void anchor_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis);
bool anchor_go(JuiEngine *engine, uint32_t node, uint32_t index);
bool parts_is_list(const JuiEngine *engine, uint32_t row);
bool parts_is_dialog(const JuiEngine *engine, uint32_t node);
uint32_t parts_focus_item(const JuiEngine *engine);
uint32_t crowd_short(const JuiEngine *engine);
uint32_t crowd_items(const JuiEngine *engine, uint32_t node, uint32_t wanted);
void frame_now(JuiEngine *engine);
JuiApplyStatus record_applied(JuiEngine *engine, const void *view, uint32_t kind);
typedef struct {
    uint32_t code;
    uint32_t surface;
    uint32_t component;
} ErrorPlace;

bool parts_error(JuiEngine *engine, ErrorPlace place, JuiBytes message);
void diagnose_fixed(JuiEngine *engine, uint32_t node);
void diagnose_unheld(JuiEngine *engine, uint32_t node);
void diagnose_painted(JuiEngine *engine, uint32_t node);
bool diagnose_node(JuiEngine *engine, uint32_t node);
void passes_run(JuiEngine *engine);

uint32_t page_basic_kind(const JuiEngine *engine, uint32_t node);
bool page_list_along(const JuiEngine *engine, uint32_t node, bool across);
uint32_t page_edge(const JuiEngine *engine, uint32_t node, bool last);
uint32_t page_edges(const JuiEngine *engine, uint32_t node);
uint32_t page_space(const JuiEngine *engine, uint32_t node);
bool page_held(const JuiEngine *engine, uint32_t node);
void page_free(JuiEngine *engine, uint32_t node, SdkSize max);
SdkSize page_own(JuiEngine *engine, uint32_t node, SdkSize box);
void page_paint(JuiEngine *engine, uint32_t node, SdkSize given);
void notice_open(JuiEngine *engine);
JuiBytes notice_words(uint32_t said);
void notice_draw(JuiEngine *engine);
void notice_place(JuiEngine *engine);
bool notice_turns(JuiEngine *engine);
void notice_window(JuiEngine *engine, SdkSize viewport);
JuiApplyStatus notice_refused(JuiEngine *engine, const RecordsError *record);
void notice_incomplete(JuiEngine *engine, const RecordsHeader *header, JuiApplyStatus status);
void notice_forget(JuiEngine *engine, uint32_t surface);
void window_report(JuiEngine *engine);
void window_reset(JuiEngine *engine);
typedef struct {
    uint32_t phase;
    SdkPoint point;
    uint32_t amount;
    uint64_t time;
    uint32_t buttons;
    uint32_t modifiers;
    int32_t raw_x;
    int32_t raw_y;
} PointerInput;

void input_pointer(JuiEngine *engine, const PointerInput *pointer);
void select_press(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer, uint32_t anchor);
bool select_drag(JuiEngine *engine, SdkPoint point);
bool capture_press(JuiEngine *engine, SdkPoint point);
bool capture_at(const JuiFrame *frame, SdkPoint point);
bool capture_move(JuiEngine *engine, SdkPoint point);
void capture_release(JuiEngine *engine);
bool capture_over(const JuiEngine *engine, uint32_t node);
JuiApplyStatus apply_log(JuiEngine *engine, const RecordsLogAppend *record);
uint32_t parts_node_at(const JuiFrame *frame, SdkPoint point);
void pan_press(JuiEngine *engine, SdkPoint point);
bool pan_move(JuiEngine *engine, SdkPoint point);
bool pan_sideways(const JuiDrag *drag, SdkPoint point);
void pan_release(JuiEngine *engine);
bool select_hold(JuiEngine *engine, const JuiTarget *target, SdkPoint point);
bool select_near(SdkPoint first, SdkPoint second);
bool select_same_place(SdkPoint first, SdkPoint second);
bool parts_edits_text(const JuiFrame *frame, uint32_t node);
bool parts_inside_raw(SdkPoint origin, SdkSize size, SdkPoint point);
uint32_t parts_focused_target(const JuiEngine *engine);
bool parts_context_held(JuiEngine *engine, const JuiTarget *target, SdkPoint within);
uint32_t parts_target_of(const JuiFrame *frame, uint32_t row, uint32_t item);
void tab_move(JuiEngine *engine, bool backward);
bool tab_resume(JuiEngine *engine);
bool tab_fixup(JuiEngine *engine);
uint32_t parts_focused_node(const JuiEngine *engine);
bool parts_activates_nothing(const JuiEngine *engine, uint32_t key);
bool parts_holds_focus(const JuiEngine *engine, uint32_t row);
uint32_t parts_list_held(const JuiEngine *engine, uint32_t node);
bool parts_says(const JuiEngine *engine, uint32_t row, uint32_t fact);
bool settle_user_input(uint32_t kind);
bool settle_beside(JuiEngine *engine, const RecordsPointer *pointer);
bool settle_first(const JuiEngine *engine, const RecordsHeader *header);
uint32_t parts_add_node(JuiFrame *frame, uint32_t row, uint32_t context, uint32_t parent);
uint32_t parts_listed_row_raw(const JuiEngine *engine, const uint8_t *bytes, uint32_t length, uint32_t index);
uint32_t parts_list_count(const JuiEngine *engine, uint32_t node);
uint32_t parts_list_position(const JuiEngine *engine, uint32_t child);
uint32_t parts_item_key(const JuiEngine *engine, uint32_t child);
void parts_cancel_press(JuiEngine *engine);
void parts_focus_reset(JuiFocus *focus);
void parts_drag_reset(JuiDrag *drag);
void parts_page_gone(JuiEngine *engine);
uint32_t scroll_owner(const JuiEngine *engine, SdkPoint point, uint32_t amount);
bool scroll_wheel(JuiEngine *engine, SdkPoint point, uint32_t amount);
void scroll_input(JuiEngine *engine, SdkPoint point, uint32_t amount);
const JuiScroll *scroll_around(const JuiFrame *frame, uint32_t node);
const JuiScroll *scroll_outside(const JuiFrame *frame, const JuiScroll *scroll);
int64_t scroll_view_start(const JuiEngine *engine, const JuiScroll *scroll);
static const JuiPlace parts_nowhere = {jui_row_none, jui_row_none};

const JuiScroll *rows_under(const JuiFrame *frame, SdkPoint point, const JuiScroll *around);
bool rows_open(const JuiScroll *scroll, bool back);
void rows_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t offset);
void rows_follow(JuiEngine *engine, const JuiScroll *scroll, int64_t way);
uint32_t rows_by(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back);
const JuiScroll *scroll_of_place(const JuiFrame *frame, JuiPlace place);
enum { scroll_step_back = 1, scroll_step_keep = 2 };
uint32_t scroll_step(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, uint32_t flags);
uint32_t scroll_by(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back);
uint32_t scroll_along(uint32_t packed, uint32_t axis);
void scroll_mark(JuiEngine *engine, uint32_t node);
bool bar_press(JuiEngine *engine, const PointerInput *pointer);
bool bar_move(JuiEngine *engine, const PointerInput *pointer);
bool bar_release(JuiEngine *engine);
void bar_hand_back(JuiEngine *engine, uint64_t time);
bool bar_hover(JuiEngine *engine, SdkPoint point);
void bar_leave(JuiEngine *engine);
void bar_tick(JuiEngine *engine);
uint32_t scroll_shifted(JuiDrag *drag, uint32_t offset);
void scroll_press(JuiEngine *engine, const PointerInput *pointer, bool finger);
bool scroll_move(JuiEngine *engine, const PointerInput *pointer);
bool scroll_release(JuiEngine *engine, uint64_t time);
void scroll_tick(JuiEngine *engine, uint64_t time);
void scroll_bounce(JuiEngine *engine, const JuiScroll *scroll);
void scroll_pull_past(JuiEngine *engine, const JuiScroll *scroll, int64_t pull);
static inline void scroll_fine_clear(JuiEngine *engine) {
    engine->drag.travel = 0;
    engine->scroll_dev = 0;
}

static inline bool scroll_fine_active(const JuiEngine *engine) {
    return (engine->scale > 0 ? engine->scale : jui_scale_unit) > jui_scale_unit;
}

static inline uint32_t scroll_fine_unit(const JuiEngine *engine) {
    return scroll_fine_active(engine) ? jui_velocity_sub : 1;
}

uint32_t scroll_fine_sample(const JuiEngine *engine, uint32_t position, int32_t raw);
int32_t scroll_fine_sub_of(const JuiEngine *engine, const JuiScroll *scroll);
bool scroll_fine_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t mag, bool forward);
void scroll_fine_settle(JuiEngine *engine, const JuiScroll *scroll, bool forward);
bool scroll_fine_spline(JuiEngine *engine, const JuiScroll *scroll, uint64_t time);
bool scroll_fine_ios_step(JuiEngine *engine, const JuiScroll *scroll);
void scroll_fine_rest(JuiEngine *engine, const JuiScroll *scroll, uint64_t time);
void scroll_fine_start(JuiEngine *engine, uint32_t position);
void scroll_fine_follow(JuiEngine *engine, const JuiScroll *scroll, uint32_t position, int32_t raw_pos);
void scroll_key(JuiEngine *engine, uint32_t key);
bool rows_key(JuiEngine *engine, uint32_t key, uint32_t from);
void scroll_reveal(JuiEngine *engine, uint32_t index);
void scroll_reveal_rect_raw(JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size);
bool scroll_target_shown(const JuiEngine *engine, uint32_t index);
bool scroll_reveal_caret(JuiEngine *engine);
void input_key(JuiEngine *engine, uint32_t key);
void input_text(JuiEngine *engine, uint32_t code_point);
void input_reveal_moved(JuiEngine *engine, uint32_t from);
void input_context(JuiEngine *engine);
void input_activate(JuiEngine *engine, uint32_t index, SdkPoint point);
void input_focus_shown(JuiEngine *engine, uint32_t index);
JuiApplyStatus access_action(JuiEngine *engine, const RecordsA11yAction *record);
bool parts_reachable(const JuiFrame *frame, uint32_t node);
bool parts_reached(const JuiFrame *frame, uint32_t node, SdkPoint point);
void scroll_pages(JuiEngine *engine, uint32_t node, uint32_t count, bool back);
void input_tick(JuiEngine *engine);
bool input_hover_again(JuiEngine *engine);
void input_scrolled(JuiEngine *engine, uint32_t node);
uint64_t input_hover_wake(const JuiEngine *engine);
JuiApplyStatus route_arrived(JuiEngine *engine, const RecordsRoute *record);
void route_flush(JuiEngine *engine);
uint32_t parts_bubble(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument);
void overlays_open(JuiEngine *engine);
void overlays_enter(JuiEngine *engine, const uint32_t *order, uint32_t count);
void overlays_reset(JuiEngine *engine);
uint32_t overlays_order(const JuiEngine *engine, uint32_t *order);
bool overlays_dismiss_outside(JuiEngine *engine, uint32_t node);
void overlays_dismiss_tab(JuiEngine *engine, uint32_t mark);
bool overlays_dismiss_unseen(JuiEngine *engine, uint32_t overlay);
uint32_t overlays_top_caller(const JuiEngine *engine);
uint32_t overlays_top_modal(const JuiEngine *engine);
SdkSize overlays_toast_room(JuiEngine *engine, uint32_t node);
enum {
    jui_scope_notice = 2,
    jui_scope_page = 3,
    jui_scope_back = 4
};

bool openers_due(const JuiEngine *engine);
void opener_alone(JuiEngine *engine, uint32_t row, uint32_t item);
bool openers_settle(JuiEngine *engine, uint32_t index);
void openers_leave(JuiEngine *engine);
bool scope_add(JuiEngine *engine, uint32_t row, uint32_t item, uint32_t trap);
void scope_drop(JuiEngine *engine, uint32_t index);
void scope_return(JuiEngine *engine, const JuiScope *scope);
void scopes_settle(JuiEngine *engine);
void scopes_notice(JuiEngine *engine, const JuiTarget *target);
bool scopes_allow(const JuiEngine *engine, uint32_t node);
typedef struct {
    uint32_t mark;
    uint32_t caller;
    uint32_t opener;
    bool items;
} JuiLeft;

bool scopes_beside(const JuiFrame *frame, uint32_t node, uint32_t marked);
void scopes_left_by_tab(const JuiEngine *engine, uint32_t node, JuiLeft *left);
uint32_t input_first_within(const JuiEngine *engine, uint32_t node, bool wrong);
void input_focus_target(JuiEngine *engine, uint32_t index);
void collection_register(JuiEngine *engine, uint32_t node);
bool collection_press(JuiEngine *engine, const JuiTarget *target, uint32_t anchor);
void collection_release(JuiEngine *engine, const JuiTarget *target, uint32_t modifiers);
bool collection_hold(JuiEngine *engine, const JuiTarget *target);
bool collection_key(JuiEngine *engine, const RecordsKey *key);
bool collection_tab_stop(const JuiEngine *engine, uint32_t index);
void shortcut_register(JuiEngine *engine, uint32_t node);
bool parts_accessibility_key_raw(const uint8_t *bytes, uint32_t length);
bool shortcut_key(JuiEngine *engine, const RecordsKey *key, uint32_t mapped);

static inline uint32_t parts_catalog_named(JuiBytes name) {
    return parts_catalog_named_raw(name.bytes, name.length);
}

static inline uint32_t parts_kind_named(JuiBytes name) {
    return parts_kind_named_raw(name.bytes, name.length);
}

static inline uint32_t parts_slot_named(uint32_t kind, JuiBytes key) {
    return parts_slot_named_raw(kind, key.bytes, key.length);
}

static inline bool parts_attribute_record(JuiBytes key) {
    return parts_attribute_record_raw(key.bytes, key.length);
}

static inline bool parts_inside(JuiRect rect, SdkPoint point) {
    return parts_inside_raw(rect.point, rect.size, point);
}

static inline uint32_t parts_listed_row(const JuiEngine *engine, JuiBytes children, uint32_t index) {
    return parts_listed_row_raw(engine, children.bytes, children.length, index);
}

static inline void scroll_reveal_rect(JuiEngine *engine, uint32_t node, JuiRect rect) {
    scroll_reveal_rect_raw(engine, node, rect.point, rect.size);
}

static inline bool parts_accessibility_key(JuiBytes key) {
    return parts_accessibility_key_raw(key.bytes, key.length);
}

#ifdef JUI_FRAME_COST
#include "frame_cost.h"
uint64_t frame_cost_now(void);
void frame_cost_hit_done(uint64_t started);
void frame_cost_tab_start(void);
void frame_cost_tab_end(void);
void frame_cost_overflow(void);
#else
static inline void frame_cost_tab_start(void) {
}

static inline void frame_cost_tab_end(void) {
}
#endif

#endif

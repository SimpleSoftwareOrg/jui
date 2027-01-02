#ifndef JUI_CORE_FRAME_SRC_CONTEXT_H
#define JUI_CORE_FRAME_SRC_CONTEXT_H

#include "core/eval/eval.h"
#include "core/frame/frame.h"

enum {
    context_word = sizeof(uint32_t),
    context_unbounded = sdk_pack_mask,
    context_flag_emptied = 16,
    context_flag_wrong = 17,
    context_flag_changed = 18,
    context_flag_hushed = 19,
    context_flag_late = 20,
    context_history_none = 0,
    context_history_quiet = 1,
    context_history_join = 2
};

static const uint32_t context_changed_flags = (1u << context_flag_changed) | (1u << context_flag_late);

typedef struct {
    uint32_t kind;
    double number;
    JuiBytes text;
} LocalValue;

typedef struct {
    RecordsWriter writer;
    uint32_t surface;
    uint8_t mode;
    bool masked;
    bool emptied;
    bool turned;
    uint32_t node;
} LocalBatch;

typedef struct {
    uint32_t first;
    uint32_t count;
} ShapeSpan;

__attribute__((warn_unused_result)) JuiEngine *context_engine(void);
void context_batch_open(LocalBatch *batch, uint32_t node);
void context_batch_put_raw(LocalBatch *batch, const uint8_t *path, uint32_t length, const LocalValue *value);
void context_batch_apply(const LocalBatch *batch);
__attribute__((warn_unused_result)) bool context_node(uint32_t node);
__attribute__((warn_unused_result)) uint32_t context_package_slot(const SdkPackage *const *packages, uint32_t count,
                                                                  const SdkPackage *package);
__attribute__((warn_unused_result)) JuiBytes context_name_from(uint32_t node);
__attribute__((warn_unused_result)) uint32_t context_child_flags(uint32_t node);
__attribute__((warn_unused_result)) JuiExprInput context_slot_input(uint32_t node, uint32_t slot);
void context_slot_value(uint32_t node, uint32_t slot, JuiValue *value);
void context_action_value(uint32_t node, uint32_t slot, JuiValue *value);
__attribute__((warn_unused_result)) bool context_slot_unbound(uint32_t node, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t context_local_flags(uint32_t node);
void context_set_local_flags(uint32_t node, uint32_t mask, bool value);
void context_set_late(uint32_t node, uint32_t owner);
void context_judge_anew(JuiEngine *engine);
void context_eval(uint32_t node, uint32_t slot, JuiValue *value);
void context_local_text(uint32_t node, JuiValue *value);
void context_log_text(uint32_t node, uint32_t slot, JuiValue *value);
__attribute__((warn_unused_result)) bool context_span_allowed(uint32_t node, const SdkTextSpan *span);
__attribute__((warn_unused_result)) bool context_local_put_raw(uint32_t node, const uint8_t *bytes, uint32_t length);
void context_local_yields(uint32_t node, bool yields);
__attribute__((warn_unused_result)) bool context_row_path(uint32_t reference, JuiBytes *path);
__attribute__((warn_unused_result)) JuiBytes context_text(uint32_t node, uint32_t slot);
__attribute__((warn_unused_result)) bool context_kept_last_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t context_share_name_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset,
                                                                    uint32_t *length_out);
__attribute__((warn_unused_result)) uint32_t context_keep_name(uint32_t node, uint32_t slot, uint32_t *offset, uint32_t *length);
__attribute__((warn_unused_result)) uint32_t context_keep_text_raw(const uint8_t *bytes, uint32_t length);
void context_place_text_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset, uint32_t *length_out);
__attribute__((warn_unused_result)) JuiBytes context_cut_text_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t context_share_text_raw(const uint8_t *bytes, uint32_t length);
void context_mark_shortened(uint32_t node);
__attribute__((warn_unused_result)) bool context_shortened(uint32_t node);
void context_box_raw(JuiEngine *engine, SdkPoint point, SdkSize size, uint32_t box);
__attribute__((warn_unused_result)) bool context_in_hand(uint32_t node);
__attribute__((warn_unused_result)) const JuiA11y *context_a11y(uint32_t node);
__attribute__((warn_unused_result)) bool context_empty(uint32_t node, uint32_t slot, bool number_counts);
__attribute__((warn_unused_result)) bool context_quiet(uint32_t node, bool empty);
__attribute__((warn_unused_result)) JuiDraw *context_new_draw(uint32_t kind, JuiRect rect, uint32_t style);
void context_draw(uint32_t kind, JuiRect rect, uint32_t style, JuiBytes text);
__attribute__((warn_unused_result)) bool context_whole_path_raw(uint32_t node, const uint8_t *bytes, uint32_t length, JuiBytes *path);
__attribute__((warn_unused_result)) bool context_slot_path(uint32_t node, uint32_t slot, JuiBytes *path);
void context_write_raw(uint32_t node, const uint8_t *path, uint32_t length, const LocalValue *value);
void context_reference(uint32_t node, uint32_t reference, JuiValue *value);
void context_package_text(uint32_t reference, JuiValue *value);
__attribute__((warn_unused_result)) JuiBytes context_figure(void);
__attribute__((warn_unused_result)) bool context_target_path(uint32_t node, uint32_t target, JuiBytes *path);
__attribute__((warn_unused_result)) bool context_call(uint32_t node, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t context_min(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool context_told_again(const JuiTold *told);
void context_told_count(uint32_t node, const JuiA11y *entry);
void context_wrong(uint32_t node, const JuiA11y *entry, bool wrong, bool tried);

#ifdef JUI_FRAME_COST
extern uint32_t jui_frame_coordinate_overflows;
#endif
__attribute__((warn_unused_result)) uint32_t context_state_index_raw(const JuiItemStates *states, uint32_t row, uint32_t item);
__attribute__((warn_unused_result)) uint32_t context_state_kept(const JuiEngine *engine, uint32_t node, uint32_t bit);
void context_state_drop(JuiItemStates *states, uint32_t index);
void context_states_drop(JuiEngine *engine, uint32_t surface, uint32_t row);
__attribute__((warn_unused_result)) JuiLocalText *context_local_for(uint32_t node);
void context_member(JuiEngine *engine, const JuiValue *object, const char *key, JuiValue *value);
__attribute__((warn_unused_result)) JuiBytes context_member_text(JuiEngine *engine, const JuiValue *object, const char *key);
__attribute__((warn_unused_result)) JuiA11y *context_a11y_entry(JuiFrame *frame, uint32_t node, bool labelled);
void context_describe_raw(uint32_t node, const uint8_t *bytes, uint32_t length, bool keep_empty);
__attribute__((warn_unused_result)) bool context_text_of_package(const SdkPackage *package, uint32_t index, JuiBytes *text);
__attribute__((warn_unused_result)) bool context_reference_text(uint32_t node, uint32_t reference, JuiBytes *text);
void context_add_shape(uint32_t kind, JuiRect rect, uint32_t style, ShapeSpan points);
__attribute__((warn_unused_result)) uint32_t context_along(SdkSize size, uint32_t axis);

static inline void context_batch_put(LocalBatch *batch, JuiBytes path, const LocalValue *value) {
    context_batch_put_raw(batch, path.bytes, path.length, value);
}

static inline void context_batch_delete(LocalBatch *batch, JuiBytes path) {
    context_batch_put_raw(batch, path.bytes, path.length, 0);
}

__attribute__((warn_unused_result)) static inline bool context_local_put(uint32_t node, JuiBytes text) {
    return context_local_put_raw(node, text.bytes, text.length);
}

__attribute__((warn_unused_result)) static inline bool context_kept_last(JuiBytes text) {
    return context_kept_last_raw(text.bytes, text.length);
}

__attribute__((warn_unused_result)) static inline uint32_t context_share_name(JuiBytes name, uint32_t *offset, uint32_t *length) {
    return context_share_name_raw(name.bytes, name.length, offset, length);
}

__attribute__((warn_unused_result)) static inline uint32_t context_keep_text(JuiBytes text) {
    return context_keep_text_raw(text.bytes, text.length);
}

static inline void context_place_text(JuiBytes text, uint32_t *offset, uint32_t *length) {
    context_place_text_raw(text.bytes, text.length, offset, length);
}

__attribute__((warn_unused_result)) static inline JuiBytes context_cut_text(JuiBytes text) {
    return context_cut_text_raw(text.bytes, text.length);
}

__attribute__((warn_unused_result)) static inline uint32_t context_share_text(JuiBytes text) {
    return context_share_text_raw(text.bytes, text.length);
}

static inline void context_box(JuiEngine *engine, JuiRect rect, uint32_t box) {
    context_box_raw(engine, rect.point, rect.size, box);
}

__attribute__((warn_unused_result)) static inline bool context_whole_path(uint32_t node, JuiBytes relative, JuiBytes *path) {
    return context_whole_path_raw(node, relative.bytes, relative.length, path);
}

static inline void context_write(uint32_t node, JuiBytes path, const LocalValue *value) {
    context_write_raw(node, path.bytes, path.length, value);
}

__attribute__((warn_unused_result)) static inline uint32_t context_state_index(const JuiItemStates *states, JuiPlace place) {
    return context_state_index_raw(states, place.row, place.item);
}

static inline void context_describe(uint32_t node, JuiBytes text, bool keep_empty) {
    context_describe_raw(node, text.bytes, text.length, keep_empty);
}

static inline void context_clear_quiet(void) {
    context_engine()->history_mode = context_history_none;
}

#endif

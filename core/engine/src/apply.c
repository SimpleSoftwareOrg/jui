#ifdef JUI_FRAME_COST
#define _POSIX_C_SOURCE 200809L
#endif
#include "shown.h"

#include <string.h>

#include "core/eval/eval.h"
#include "core/frame/refuse.h"
#include "core/host/host.h"
#include "core/frame/window.h"

static const uint32_t tab_rounds = 4;
static const uint32_t layout_rounds = 3;
static const uint32_t reveal_rounds = 2;

static bool key_release(const void *view, uint32_t kind) {
    const RecordsKey *record = view;
    return kind == records_kind_key && record->phase != records_key_down;
}

static const uint32_t numbered_kinds = 1u << records_kind_commit | 1u << records_kind_catalog | 1u << records_kind_surface_create |
                                       1u << records_kind_surface_delete | 1u << records_kind_component | 1u << records_kind_property |
                                       1u << records_kind_children | 1u << records_kind_data_write | 1u << records_kind_data_delete |
                                       1u << records_kind_log_append | 1u << records_kind_answered;

static void note_input(JuiEngine *engine, const RecordsHeader *header) {
    bool user = settle_user_input(header->kind);
    if (settle_first(engine, header)) {
        frame_now(engine);
    }
    if ((numbered_kinds >> header->kind & 1u) != 0) {
        engine->protocol_sequence = header->sequence;
    } else if (header->kind >= records_kind_pointer) {
        engine->input_cause = header->sequence;
    }
    jui_frame_enter(engine);
    if (user) {
        engine->input_unsettled = true;
    }
    if (header->kind == records_kind_key || header->kind == records_kind_text) {
        engine->sent_now.sequence = 0;
    }
    shown_record(engine, header);
}

static bool record_aligned(const uint8_t *bytes) {
    uintptr_t address = 0;
    memcpy(&address, &bytes, sizeof address);
    return address % records_align == 0;
}

static void tries_settle(JuiEngine *engine) {
    if (!engine->tried.waits) {
        return;
    }
    frame_now(engine);
    engine->tried.waits = false;
    engine->input_unsettled = true;
    uint32_t area = jui_frame_find(&engine->frame, engine->tried.area.row, engine->tried.area.item);
    uint32_t first = area != jui_row_none ? input_first_within(engine, area, true) : jui_row_none;
    if (first != jui_row_none) {
        engine->focus.keyboard = jui_focus_shown;
        input_focus_shown(engine, first);
    }
}

JuiApplyStatus jui_engine_apply(JuiEngine *engine, JuiBytes record) {
    if (record.length == 0 || !record_aligned(record.bytes) || records_check(record.bytes, record.length) != record.length) {
        return jui_apply_malformed;
    }
    const void *view = record.bytes;
    const RecordsHeader *header = view;
    if (key_release(view, header->kind) || (header->kind == records_kind_pointer && settle_beside(engine, view))) {
        return jui_apply_ok;
    }
    note_input(engine, header);
    jui_expr_forget(&engine->expr);
    JuiApplyStatus status = record_applied(engine, view, header->kind);
    tries_settle(engine);
    shown_applied(engine, header);
    if (status == jui_apply_ok && engine->awaits.count != 0) {
        jui_frame_awaits_written(engine, view, header->kind);
    }
    notice_incomplete(engine, header, status);
    return status;
}

static void host_records_reset(JuiEngine *engine) {
    engine->notice_height = 0;
    memset(engine->notices, 0, sizeof engine->notices);
    memset(&engine->viewport_record, 0, sizeof engine->viewport_record);
    memset(&engine->preferences_record, 0, sizeof engine->preferences_record);
    memset(&engine->calls, 0, sizeof engine->calls);
    engine->calls.route.row = jui_row_none;
    jui_host_phone(false);
}

static void clear_pointer(JuiEngine *engine) {
    memset(&engine->item_states, 0, sizeof engine->item_states);
    memset(&engine->typed, 0, sizeof engine->typed);
    memset(&engine->awaits, 0, sizeof engine->awaits);
    engine->press = (JuiPress){.place = parts_nowhere};
    engine->acted = engine->press;
    engine->effect = (JuiPressEffect){.place = parts_nowhere};
    memset(&engine->shown, 0, sizeof engine->shown);
    engine->sent = (JuiSent){0};
    engine->sent_now = (JuiSentNow){0};
    engine->meant = (JuiMeant){.place = parts_nowhere, .told = parts_nowhere};
    engine->history_mode = 0;
    engine->history_dropped = 0;
}

static void stores_init(JuiEngine *engine) {
    jui_tables_init(&engine->tables);
    jui_data_init(&engine->data);
    jui_log_init(&engine->logs);
}

static void numbers_init(JuiEngine *engine) {
    engine->protocol_sequence = 0;
    engine->answered = 0;
    engine->input_cause = 0;
}

void jui_engine_init(JuiEngine *engine) {
    stores_init(engine);
    memset(&engine->frame, 0, sizeof engine->frame);
    parts_focus_reset(&engine->focus);
    catalogs_reset(engine);
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, 1);
    engine->surface = jui_row_none;
    engine->viewport = 0;
    engine->primary_modifier = records_modifier_control;
    clear_pointer(engine);
    engine->scale = jui_scale_unit;
    engine->wall = 0;
    overlays_reset(engine);
    numbers_init(engine);
    jui_frame_content_changed(engine);
    host_records_reset(engine);
    window_reset(engine);
    jui_frame_package_windows_clear();
}

uint32_t jui_engine_take_requests(JuiEngine *engine) {
    uint32_t requests = engine->requests;
    engine->requests = 0;
    return requests;
}

static bool focus_settled(JuiEngine *engine) {
    uint32_t row = engine->focus.row;
    uint32_t item = engine->focus.item;
    scopes_settle(engine);
    bool fixed = tab_fixup(engine);
    return fixed || engine->focus.row != row || engine->focus.item != item;
}

#ifdef JUI_FRAME_COST
#include <time.h>

enum {
    ns_per_sec = 1000000000
};

extern uint32_t jui_frame_coordinate_overflows;

static JuiFrameCost cost_state;
static uint64_t tab_started_ns;

JuiFrameCost *jui_frame_cost_state(void) {
    return &cost_state;
}

void jui_frame_cost_reset(void) {
    memset(&cost_state, 0, sizeof cost_state);
    jui_frame_coordinate_overflows = 0;
}

uint64_t frame_cost_now(void) {
    struct timespec moment;
    if (clock_gettime(CLOCK_MONOTONIC, &moment) != 0) {
        cost_state.clock_failures++;
        return 0;
    }
    return (uint64_t)moment.tv_sec * ns_per_sec + (uint64_t)moment.tv_nsec;
}

void frame_cost_hit_done(uint64_t started) {
    cost_state.hit_calls++;
    cost_state.hit_test_ns += frame_cost_now() - started;
}

void frame_cost_tab_start(void) {
    tab_started_ns = frame_cost_now();
}

void frame_cost_tab_end(void) {
    cost_state.tab_calls++;
    cost_state.tab_order_ns += frame_cost_now() - tab_started_ns;
}

void frame_cost_overflow(void) {
    cost_state.overflows++;
}

static void frame_cost_check_overflow(const JuiFrame *frame) {
    if (frame->nodes >= ((uint64_t)1 << JUI_ORDER_RANK_BITS) ||
        frame->target_count >= ((uint64_t)1 << JUI_ORDER_INDEX_BITS)) {
        frame_cost_overflow();
    }
}
#endif

static void lay_out(JuiEngine *engine) {
#ifdef JUI_FRAME_COST
    cost_state.rebuilds++;
    uint64_t started = frame_cost_now();
    build_frame(engine);
    cost_state.build_ns += frame_cost_now() - started;
#else
    build_frame(engine);
#endif
    passes_run(engine);
    uint32_t list = crowd_short(engine);
    if (list != jui_row_none) {
        jui_frame_refuse(&engine->frame, jui_limit_components, jui_frame_node_cap, list);
    }
#ifdef JUI_FRAME_COST
    frame_cost_check_overflow(&engine->frame);
#endif
}

static void rebuild(JuiEngine *engine) {
    lay_out(engine);
    for (uint32_t round = 1; round <= layout_rounds && layout_unsettled(engine, round == layout_rounds) && round < layout_rounds; round++) {
        lay_out(engine);
    }
}

static void resume_tab(JuiEngine *engine) {
    for (uint32_t round = 0; round < tab_rounds && tab_resume(engine); round++) {
        rebuild(engine);
        scopes_settle(engine);
    }
}

static void reveal_caret(JuiEngine *engine) {
    for (uint32_t round = 0; round < reveal_rounds; round++) {
        if (scroll_reveal_caret(engine)) {
            rebuild(engine);
            scopes_settle(engine);
        }
    }
}

void jui_engine_frame(JuiEngine *engine) {
    input_tick(engine);
    input_press_frame(engine);
#ifdef JUI_FRAME_COST
    uint64_t frame_started = frame_cost_now();
    frame_now(engine);
    cost_state.frame_ns += frame_cost_now() - frame_started;
#else
    frame_now(engine);
#endif
    engine->frame.ways.shown = true;
    shown_handed(engine);
}

static void build_settled(JuiEngine *engine) {
    rebuild(engine);
    if (input_hover_again(engine)) {
        rebuild(engine);
    }
    if (focus_settled(engine)) {
        rebuild(engine);
        scopes_settle(engine);
    }
    if (jui_frame_editor_carry(engine)) {
        rebuild(engine);
    }
}

static void reset_unsettled(JuiEngine *engine) {
    bool changed = engine->data_unsettled || engine->tree_unsettled;
    if (engine->tree_unsettled) {
        jui_frame_content_changed(engine);
    }
    if (changed) {
        turn_keep(engine, true);
    }
    hold_keep(engine, changed);
    engine->input_unsettled = false;
    engine->data_unsettled = false;
    engine->tree_unsettled = false;
}

void frame_now(JuiEngine *engine) {
    jui_frame_enter(engine);
    reset_unsettled(engine);
    notice_place(engine);
    build_settled(engine);
    resume_tab(engine);
    while (notice_turns(engine)) {
        build_settled(engine);
    }
    hold_keep(engine, false);
    route_flush(engine);
    reveal_caret(engine);
    if (engine->frame.ways.effect.draw == UINT32_MAX) {
        engine->effect.flags = 0;
    }
    engine->frame.digest = jui_frame_digest(&engine->frame);
    window_report(engine);
    jui_tables_clean(&engine->tables);
}

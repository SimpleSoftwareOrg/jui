#include <stddef.h>
#include "context.h"
#include "core/frame/acts.h"
#include "core/frame/names.h"
#include "core/frame/refuse.h"

static bool named_action(JuiEngine *engine, JuiValue value) {
    static const uint8_t name[] = "name";
    JuiBytes field = {name, sizeof name - 1};
    JuiValue named = jui_expr_key(&engine->expr, &engine->data, value, field);
    return named.type == jui_type_string;
}

JuiSpace jui_frame_payload(const JuiEngine *engine) {
    uint32_t start = engine->writer.used + sizeof(RecordsAction);
    return start < jui_outbox_bytes ? (JuiSpace){engine->writer.buffer + start, jui_outbox_bytes - start} : (JuiSpace){0, 0};
}

static uint32_t payload_of(JuiEngine *engine, uint32_t node, uint32_t slot, bool *dispatched) {
    engine->routing.collect_open = true;
    engine->routing.mute_refusal = engine->key_repeated;
    JuiValue value = context_action_value(node, slot);
    engine->routing.collect_open = false;
    *dispatched = value.type == jui_type_object && named_action(engine, value);
    if (value.type != jui_type_object) {
        return 0;
    }
    return jui_expr_constant(&engine->expr, &engine->data, value, jui_frame_payload(engine));
}

static uint64_t time_of(const JuiEngine *engine) {
    return engine->wall;
}

static void fill(JuiEngine *engine, RecordsAction *record, uint32_t row, uint32_t length) {
    record->surface = jui_component_surface(&engine->tables, row);
    record->component = jui_component_slot_id(&engine->tables, row);
    record->input = engine->input_cause;
    record->flags = 0;
    record->time = time_of(engine);
    record->payload = records_writer_tail(&engine->writer, engine->writer.buffer + engine->writer.used, length);
    record->digest = engine->frame.digest;
}

static void keep_digest(JuiEngine *engine) {
    if (engine->action_count < jui_action_digest_cap) {
        engine->action_digest[engine->action_count] = engine->frame.digest;
    }
    engine->action_count++;
}

bool jui_frame_send(JuiEngine *engine, uint32_t row, uint32_t length) {
    RecordsAction *record = length > 0 ? records_writer_start(&engine->writer, records_kind_action, engine->input_cause) : 0;
    if (record == 0) {
        return false;
    }
    fill(engine, record, row, length);
    if (records_writer_finish(&engine->writer) == 0) {
        return false;
    }
    keep_digest(engine);
    return true;
}

void jui_frame_say(JuiEngine *engine, uint32_t row, uint32_t kind) {
    JuiNotice *notice = &engine->notices[engine->surface];
    if (notice->said != kind) {
        notice->said = kind & UINT8_MAX;
        notice->times = 0;
        notice->revision = 0;
        engine->frame.loss[jui_limit_action] = (JuiLoss){row, jui_outbox_bytes};
    }
}

static uint32_t unsent_for(const JuiEngine *engine) {
    enum { halves = 2 };
    return engine->writer.used > jui_outbox_bytes / halves ? jui_said_waiting : jui_said_too_long;
}

static void judge_anew(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t node = 0; node < frame->nodes && engine->item_states.count > 0; node++) {
        if ((context_local_flags(node) >> context_flag_late & 1) != 0) {
            context_set_local_flag(node, context_flag_late, false);
            context_set_local_flag(jui_frame_hinted_by(frame, node), context_flag_changed, true);
        }
    }
    context_set_local_flag(0, context_flag_sent, true);
}

static void send_counted(JuiEngine *engine, uint32_t node, uint32_t length, bool dispatched) {
    uint32_t row = engine->frame.row[node];
    bool sent = jui_frame_send(engine, row, length);
    if (sent) {
        judge_anew(engine);
    }
    jui_frame_typed_end(engine, node);
    engine->frame.refused += sent ? 0 : 1;
    if (dispatched) {
        engine->lost_acts += sent ? 0 : 1;
        jui_frame_say(engine, row, sent ? jui_said_nothing : unsent_for(engine));
    }
}

uint32_t sdk_action(SdkNode node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    if (engine->focus.keyboard == jui_focus_unseen) {
        return 0;
    }
    if (!context_node(node) || context_call(node, slot)) {
        return 1;
    }
    if (jui_act_refused(engine, node, true)) {
        return 0;
    }
    bool dispatched = false;
    uint32_t length = payload_of(engine, node, slot, &dispatched);
    if (dispatched || jui_eval_route_open_state(&engine->routing) == jui_open_none) {
        send_counted(engine, node, length, dispatched);
    }
    return 1;
}

uint32_t sdk_acts(SdkNode node, uint32_t slot, uint32_t rows) {
    if (!context_node(node)) {
        return 0;
    }
    bool acts = context_eval(node, slot).type == jui_type_object;
    if (!acts && rows > 0) {
        jui_frame_refuse(&context_engine()->frame, jui_limit_rows, rows, node);
    }
    return acts ? 1 : 0;
}

uint64_t jui_engine_action_digest(const JuiEngine *engine, uint32_t index) {
    return index < engine->action_count && index < jui_action_digest_cap ? engine->action_digest[index] : 0;
}

void jui_engine_outbox_clear(JuiEngine *engine) {
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, engine->writer.sequence);
    engine->action_count = 0;
}

JuiBytes jui_engine_outbox(const JuiEngine *engine) {
    JuiBytes bytes = {engine->outbox, engine->writer.used};
    return bytes;
}

JuiBytes jui_frame_text(const JuiFrame *frame, uint32_t offset, uint32_t length) {
    uint32_t place = offset - jui_text_in_place;
    if (place < offsetof(JuiEngine, expr)) {
        return (JuiBytes){(const uint8_t *)frame - offsetof(JuiEngine, frame) + place, length};
    }
    bool kept = offset == jui_text_unread || offset + length <= frame->text_used;
    return (JuiBytes){frame->text + offset, kept ? length : 0};
}

JuiBytes jui_frame_words(const JuiFrame *frame, const JuiDraw *draw) {
    return jui_frame_text(frame, draw->text_offset, draw->text_length);
}

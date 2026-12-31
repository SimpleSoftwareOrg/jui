#include <stddef.h>
#include "context.h"
#include "core/frame/acts.h"
#include "core/frame/refuse.h"

static bool named_action(JuiEngine *engine, const JuiValue *value) {
    static const uint8_t name[] = "name";
    JuiBytes field = {name, sizeof name - 1};
    JuiValue named;
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_key_raw(&store, value, &field, &named);
    return named.type == jui_type_string;
}

static uint32_t payload_of(JuiEngine *engine, uint32_t node, uint32_t slot, bool *dispatched) {
    engine->routing.collect_open = true;
    engine->routing.mute_refusal = engine->key_repeated;
    JuiValue value;
    context_action_value(node, slot, &value);
    engine->routing.collect_open = false;
    if (value.type != jui_type_object) {
        return 0;
    }
    *dispatched = named_action(engine, &value);
    JuiSpace space = jui_frame_payload(engine);
    return jui_expr_constant_raw(&engine->expr, &engine->data, &value, &space);
}

static uint64_t time_of(const JuiEngine *engine) {
    return engine->wall;
}

static void fill(JuiEngine *engine, RecordsAction *record, uint32_t row, uint32_t length) {
    record->surface = jui_component_surface(&engine->tables, row);
    record->component = jui_component_slot_id(&engine->tables, row);
    record->input = engine->input_cause;
    record->time = time_of(engine);
    record->payload = records_writer_tail(&engine->writer, engine->writer.buffer + engine->writer.used, length);
    record->digest = engine->frame.digest;
    record->seen = engine->protocol_sequence;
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

__attribute__((noinline)) void jui_frame_say(JuiEngine *engine, uint32_t row, uint32_t kind) {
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

static uint32_t payload_hash(JuiEngine *engine, uint32_t length) {
    return jui_bytes_hash((JuiBytes){jui_frame_payload(engine).bytes, length});
}

static void note_sent(JuiEngine *engine, uint32_t node, uint32_t slot, uint32_t payload) {
    const JuiTables *tables = &engine->tables;
    uint32_t row = engine->frame.row[node];
    engine->sent[engine->sent_next % jui_sent_cap] = (JuiSent){
        .time = engine->clock,
        .sequence = engine->writer.sequence - 1,
        .input = engine->input_cause,
        .name = tables->id_hash[row],
        .item = engine->frame.item[node],
        .slot = slot,
        .payload = payload,
        .kind = jui_component_kind(tables, row) & UINT16_MAX,
        .catalog = jui_component_catalog(tables, row) & UINT16_MAX,
    };
    engine->sent_next++;
}

static void send_counted(JuiEngine *engine, uint32_t node, uint32_t slot, uint32_t length) {
    uint32_t row = engine->frame.row[node];
    uint32_t payload = payload_hash(engine, length);
    bool sent = jui_frame_send(engine, row, length);
    if (sent) {
        note_sent(engine, node, slot, payload);
        context_judge_anew(engine);
    }
    jui_frame_typed_end(engine, node);
    engine->awaits.sent_node = sent ? node + 1 : 0;
    engine->frame.refused += sent ? 0 : 1;
}

static void say_sent(JuiEngine *engine, uint32_t node) {
    bool sent = engine->awaits.sent_node != 0;
    engine->lost_acts += sent ? 0 : 1;
    jui_frame_say(engine, engine->frame.row[node], sent ? jui_said_nothing : unsent_for(engine));
}

uint32_t sdk_action(SdkNode node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    engine->awaits.sent_node = 0;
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
        send_counted(engine, node, slot, length);
    }
    if (dispatched) {
        say_sent(engine, node);
    }
    return 1;
}

bool jui_frame_sends(JuiEngine *engine, uint32_t node, const JuiSent *sent) {
    bool dispatched = false;
    uint32_t length = payload_of(engine, node, sent->slot, &dispatched);
    return dispatched && payload_hash(engine, length) == sent->payload;
}

uint32_t sdk_acts(SdkNode node, uint32_t slot, uint32_t rows) {
    if (!context_node(node)) {
        return 0;
    }
    JuiValue value;
    context_eval(node, slot, &value);
    bool acts = value.type == jui_type_object;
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

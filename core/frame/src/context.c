#include "context.h"

#include "core/frame/refuse.h"
#include "core/frame/scroll.h"

#include <stddef.h>
#include <string.h>

enum {
    utf8_tail_mask = 0xC0,
    utf8_tail = 0x80,
    cut_mark_bytes = 3,
    whole_text_bytes = jui_frame_text_bytes - cut_mark_bytes,
    heading_levels = 6,
    in_place_limit = 1 << 19,
    half = 2
};

_Static_assert(offsetof(JuiEngine, expr) < in_place_limit, "place_of finds each byte of the stores");

bool context_node(uint32_t node) {
    return node < context_engine()->frame.nodes;
}

uint32_t context_min(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

bool context_slot_unbound(uint32_t node, uint32_t slot) {
    const JuiEngine *engine = context_engine();
    return context_node(node) && slot < sdk_slot_count && jui_component_field(&engine->tables, engine->frame.row[node], slot).length == 0;
}

static void unbound_value(uint32_t node, uint32_t slot, JuiValue *value) {
    memset(value, 0, sizeof *value);
    if (slot < sdk_slot_count && (context_local_flags(node) >> slot & 1) != 0) {
        value->type = jui_type_bool;
        value->flag = true;
    }
}

JuiExprInput context_slot_input(uint32_t node, uint32_t slot) {
    const JuiEngine *engine = context_engine();
    uint32_t item = engine->frame.index[node];
    JuiExprInput input = {jui_component_field(&engine->tables, engine->frame.row[node], slot), &engine->data, engine->frame.context[node],
                          item == jui_row_none ? 0 : item};
    return input;
}

static void evaluated(uint32_t node, const JuiExprInput *input, bool activated, JuiValue *value) {
    JuiEngine *engine = context_engine();
    JuiRoute route = {jui_component_surface(&engine->tables, engine->frame.row[node]), RECORDS_NONE, 0, activated, true, false, 0,
                      jui_route_all_remote, &engine->routing.names, &engine->routing};
    memset(value, 0, sizeof *value);
    engine->frame.heading.kept = false;
    JuiRouted routed = jui_eval_route_raw(&engine->expr, input, &route, value);
    if (routed.status == jui_expr_full) {
        jui_frame_refuse(&engine->frame, jui_limit_values, jui_expr_member_cap, node);
    }
    if (routed.unread) {
        jui_component_note(&engine->tables, engine->frame.row[node], jui_note_unread);
    }
    if (routed.state != jui_routed_value) {
        memset(value, 0, sizeof *value);
    }
}

void context_slot_value(uint32_t node, uint32_t slot, JuiValue *value) {
    JuiExpr *expr = &context_engine()->expr;
    JuiExprInput input = context_slot_input(node, slot);
    if (input.program.length == 0) {
        unbound_value(node, slot, value);
        return;
    }
    if (!jui_expr_kept_raw(expr, input.program.bytes, value)) {
        evaluated(node, &input, false, value);
        jui_expr_keep_raw(expr, input.program.bytes, input.program.length, value);
    }
}

void context_action_value(uint32_t node, uint32_t slot, JuiValue *value) {
    JuiExprInput input = context_slot_input(node, slot);
    if (input.program.length == 0) {
        unbound_value(node, slot, value);
        return;
    }
    evaluated(node, &input, context_engine()->activating, value);
}

static const uint8_t field_label[] = {'l', 'a', 'b', 'e', 'l'};
static const uint8_t field_value[] = {'v', 'a', 'l', 'u', 'e'};
static const uint8_t field_message[] = {'m', 'e', 's', 's', 'a', 'g', 'e'};
static const uint8_t field_condition[] = {'c', 'o', 'n', 'd', 'i', 't', 'i', 'o', 'n'};
static const uint8_t field_title[] = {'t', 'i', 't', 'l', 'e'};

static JuiBytes field_key(uint32_t field) {
    switch (field) {
    case sdk_option_label: return (JuiBytes){field_label, sizeof field_label};
    case sdk_option_message: return (JuiBytes){field_message, sizeof field_message};
    case sdk_option_condition: return (JuiBytes){field_condition, sizeof field_condition};
    case sdk_option_title: return (JuiBytes){field_title, sizeof field_title};
    default: return (JuiBytes){field_value, sizeof field_value};
    }
}

static void option_eval(uint32_t node, uint32_t option, JuiValue *value) {
    JuiEngine *engine = context_engine();
    uint32_t field = (option >> sdk_option_field_shift & sdk_option_field_mask) - 1;
    JuiValue list;
    context_slot_value(node, option & sdk_option_slot_mask, &list);
    JuiExprStore store = {&engine->expr, &engine->data};
    jui_expr_item_raw(&store, &list, option >> sdk_option_index_shift, value);
    JuiBytes key = field_key(field);
    if (value->type == jui_type_object || value->type == jui_type_node) {
        jui_expr_key_raw(&store, value, &key, value);
    }
}

static void own_text(uint32_t node, uint32_t slot, JuiValue *value) {
    if ((slot & sdk_option_slot_mask) == sdk_ref_local) {
        context_local_text(node, value);
    } else {
        context_log_text(node, slot, value);
    }
}

static bool package_text(uint32_t base) {
    return base == sdk_ref_row || base == sdk_ref_scratch || base == sdk_ref_figure || base == sdk_ref_required;
}

void context_eval(uint32_t node, uint32_t slot, JuiValue *value) {
    memset(value, 0, sizeof *value);
    uint32_t base = slot & sdk_option_slot_mask;
    if (!context_node(node)) {
        return;
    }
    if (base == sdk_ref_model || base == sdk_ref_argument || base == sdk_ref_argument_path) {
        context_reference(node, slot, value);
    } else if (package_text(base)) {
        context_package_text(slot, value);
    } else if (base == sdk_ref_local || base == sdk_ref_log) {
        own_text(node, slot, value);
    } else if ((slot >> sdk_option_field_shift & sdk_option_field_mask) != 0) {
        option_eval(node, slot, value);
    } else {
        context_slot_value(node, slot, value);
    }
}

static uint32_t heading_marks(JuiBytes text) {
    uint32_t marks = 0;
    while (marks < text.length && text.bytes[marks] == '#') {
        marks++;
    }
    if (marks == 0 || marks > heading_levels || marks + 1 >= text.length || text.bytes[marks] != ' ') {
        return 0;
    }
    for (uint32_t i = marks; i < text.length; i++) {
        if (text.bytes[i] == '\n') {
            return 0;
        }
    }
    return marks;
}

static JuiBytes whole_text(uint32_t node, uint32_t slot) {
    JuiBytes text = {0, 0};
    context_engine()->frame.text_evals++;
    context_engine()->frame.heading.kept = false;
    JuiValue value;
    context_eval(node, slot, &value);
    bool known = jui_expr_text_raw(&context_engine()->expr, &value, &text) == jui_expr_ok;
    return (JuiBytes){text.bytes, known ? text.length : 0};
}

static const JuiHeading *heading_at(uint32_t node, uint32_t slot) {
    JuiHeading *heading = &context_engine()->frame.heading;
    if (!heading->kept || heading->node != node || heading->slot != slot) {
        JuiBytes text = whole_text(node, slot);
        *heading = (JuiHeading){text, node, slot, heading_marks(text), true};
    }
    return heading;
}

static JuiBytes heading_text(uint32_t node, uint32_t slot) {
    const JuiHeading *heading = heading_at(node, slot);
    uint32_t skipped = heading->marks > 0 ? heading->marks + 1 : 0;
    return (JuiBytes){heading->text.bytes + skipped, heading->text.length - skipped};
}

JuiBytes context_text(uint32_t node, uint32_t slot) {
    if (!context_node(node)) {
        return (JuiBytes){0, 0};
    }
    bool heading = (slot & ~(uint32_t)sdk_option_slot_mask) == (sdk_option_heading + 1) << sdk_option_field_shift;
    return heading ? heading_text(node, slot & sdk_option_slot_mask) : whole_text(node, slot);
}

uint32_t sdk_heading(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return 0;
    }
    context_engine()->frame.heading.kept = false;
    return heading_at(node, slot)->marks;
}

uint32_t context_keep_text_raw(const uint8_t *bytes, uint32_t length) {
    JuiFrame *frame = &context_engine()->frame;
    uint32_t offset = frame->text_used;
    if (length > 0 && offset + length > whole_text_bytes) {
        jui_frame_refuse(frame, jui_limit_text, jui_frame_text_bytes, frame->current);
        return offset;
    }
    if (length > 0) {
        memmove(frame->text + offset, bytes, length);
    }
    frame->text_used += length;
    return offset;
}

bool context_kept_last_raw(const uint8_t *bytes, uint32_t length) {
    const JuiFrame *frame = &context_engine()->frame;
    bool fits = length > 0 && length <= frame->text_used;
    return fits && memcmp(frame->text + frame->text_used - length, bytes, length) == 0;
}

uint32_t context_share_text_raw(const uint8_t *bytes, uint32_t length) {
    return context_kept_last_raw(bytes, length) ? context_engine()->frame.text_used - length : context_keep_text_raw(bytes, length);
}

void context_mark_shortened(uint32_t node) {
    JuiFrame *frame = &context_engine()->frame;
    if (node < jui_frame_node_cap) {
        frame->marks.shortened[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    }
    JuiA11y *entry = context_a11y_entry(frame, node, false);
    if (entry != 0) {
        entry->flags |= sdk_a11y_shortened;
    }
}

bool context_shortened(uint32_t node) {
    const JuiFrame *frame = &context_engine()->frame;
    return node < jui_frame_node_cap &&
           (frame->marks.shortened[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

static bool inside_letter(JuiBytes text, uint32_t end) {
    return end < text.length && (text.bytes[end] & utf8_tail_mask) == utf8_tail;
}

JuiBytes context_cut_text_raw(const uint8_t *bytes, uint32_t length) {
    JuiBytes text = {bytes, length};
    static const uint8_t mark[cut_mark_bytes] = {0xE2, 0x80, 0xA6};
    JuiFrame *frame = &context_engine()->frame;
    uint32_t offset = context_min(frame->text_used, whole_text_bytes);
    uint32_t room = whole_text_bytes - offset;
    uint32_t kept = context_min(length, room);
    while (kept > 0 && inside_letter(text, kept)) {
        kept--;
    }
    uint32_t end = length + cut_mark_bytes <= room ? length : room;
    uint8_t *place = frame->text + offset;
    memmove(place, bytes, kept);
    memset(place + kept, ' ', end - kept);
    memcpy(place + end, mark, sizeof mark);
    return (JuiBytes){place, end + cut_mark_bytes};
}

static uint32_t place_of(JuiBytes text) {
    const uint8_t *stores = (const uint8_t *)context_engine();
    uint32_t place = 0;
    uint32_t step = in_place_limit / half;
    while (stores + place != text.bytes && step > 0) {
        if (stores + place + step <= text.bytes) {
            place += step;
        }
        step /= half;
    }
    return stores + place == text.bytes ? place : in_place_limit;
}

void context_place_text_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset, uint32_t *length_out) {
    JuiBytes text = {bytes, length};
    JuiFrame *frame = &context_engine()->frame;
    uint32_t place = place_of(text);
    if (length > 0 && place < offsetof(JuiEngine, expr)) {
        frame->unread = jui_bytes_mix(frame->unread, text);
        *offset = jui_text_in_place + place;
        *length_out = length;
        return;
    }
    *offset = context_keep_text_raw(bytes, length);
    *length_out = frame->text_used - *offset;
}

static void keep_words(JuiFrame *frame, JuiDraw *draw, JuiBytes text) {
    JuiRect rect = {draw->point, draw->size};
    if (text.length > 0 && draw->kind == jui_draw_text && jui_frame_unseen(frame, frame->current, rect)) {
        frame->unread = jui_bytes_mix(frame->unread, text);
        draw->text_offset = jui_text_unread;
        draw->text_length = 0;
        return;
    }
    context_place_text(text, &draw->text_offset, &draw->text_length);
    if (text.length > 0 && draw->text_length == 0) {
        draw->text_length = context_cut_text(text).length;
        frame->text_used = jui_frame_text_bytes;
        draw->text_offset = frame->text_used - draw->text_length;
        context_mark_shortened(frame->current);
    }
}

JuiDraw *context_new_draw(uint32_t kind, JuiRect rect, uint32_t style) {
    JuiFrame *frame = &context_engine()->frame;
    uint32_t node = frame->current;
    if (frame->draw_count >= jui_draw_tight && jui_frame_unseen(frame, node, rect)) {
        return 0;
    }
    if (frame->draw_count >= jui_draw_cap) {
        jui_frame_refuse(frame, jui_limit_draws, jui_draw_cap, node);
        return 0;
    }
    JuiDraw *draw = &frame->draws[frame->draw_count++];
    draw->kind = kind;
    draw->point = rect.point;
    draw->size = rect.size;
    draw->style = style;
    draw->clip = frame->clip[node];
    draw->node = node;
    return draw;
}

void context_draw(uint32_t kind, JuiRect rect, uint32_t style, JuiBytes text) {
    JuiDraw *draw = context_new_draw(kind, rect, style);
    if (draw != 0) {
        keep_words(&context_engine()->frame, draw, text);
    }
}

uint32_t context_package_slot(const SdkPackage *const *packages, uint32_t count, const SdkPackage *package) {
    uint32_t slot = 0;
    while (slot < count && packages[slot] != package) {
        slot++;
    }
    return slot;
}

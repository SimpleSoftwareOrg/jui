#include "parts.h"

#include "core/frame/motion.h"

#include <string.h>

#include "core/frame/refuse.h"
#include "core/host/host.h"
#include "rt/conv.h"

enum {
    message_bytes = 80,
    decimal = 10,
    halves = 2,
    returns_most = 2,
    notice_row = 0x7fffffff,
    notice_draws = 4,
    shown_limits = (1 << jui_limit_shown) - 1,
    signs_told = 1 << jui_limit_count,
    signs_named = 4,
    sign_base = 16,
    sign_least = 0x1000
};

static const uint8_t words[jui_said_count][jui_notice_text_bytes] = {"Some content is not shown", "Not sent: too much text", "The last step may be lost",
                                                                     "Not sent: the page has just changed", "Not sent: too many steps waiting"};

static const char limit_names[] = "components\0drawn parts\0bytes of text\0values\0chart points\0controls\0scroll areas\0overlays\0"
                                  "accessible parts\0named fields\0descriptions\0check messages\0bytes in an action\0shortcuts\0marks of a kind\0pictures\0"
                                  "kept choices\0accessible parts inside controls\0"
                                  "rows without `action` are sorted or filtered";

typedef struct {
    uint8_t bytes[message_bytes];
    uint32_t length;
} Message;

__attribute__((noinline, minsize)) static void put(Message *message, const char *text) {
    for (uint32_t i = 0; text[i] != 0; i++) {
        memcpy(message->bytes + message->length, text + i, 1);
        message->length++;
    }
}

__attribute__((noinline, minsize)) static void put_number(Message *message, const char *before, uint32_t number, uint32_t least) {
    uint32_t base = least == 1 ? decimal : sign_base;
    static const uint8_t digits[] = "0123456789ABCDEF";
    put(message, before);
    uint32_t unit = least;
    while (number / unit >= base) {
        unit *= base;
    }
    for (; unit > 0; unit /= base) {
        message->bytes[message->length] = digits[number / unit % base];
        message->length++;
    }
}

static bool send(JuiEngine *engine, uint32_t row, const Message *message) {
    uint32_t component = row != jui_row_none ? jui_component_slot_id(&engine->tables, row) : RECORDS_NONE;
    ErrorPlace place = {records_code_validation_failed, engine->surface, component};
    return parts_error(engine, place, (JuiBytes){message->bytes, message->length});
}

static bool unsent(const JuiEngine *engine) {
    uint32_t said = engine->notices[engine->surface].said;
    return said == jui_said_too_long || said == jui_said_waiting;
}

static bool send_loss(JuiEngine *engine, uint32_t limit) {
    const JuiLoss *loss = &engine->frame.loss[limit];
    const char *name = limit_names;
    for (uint32_t i = 0; i < limit; i++) {
        name += strlen(name) + 1;
    }
    bool waiting = limit == jui_limit_action && engine->notices[engine->surface].said == jui_said_waiting;
    Message message = {{0}, 0};
    put_number(&message, "At most ", loss->cap, 1);
    put(&message, " ");
    put(&message, waiting ? "bytes of waiting actions; the last is not sent" : name);
    if (limit != jui_limit_rows && !waiting) {
        put(&message, limit == jui_limit_action ? "; it is not sent" : " in a frame; the rest is left out");
    }
    return send(engine, loss->row, &message);
}

__attribute__((minsize)) static void tell(JuiEngine *engine, JuiNotice *notice) {
    for (uint32_t limit = 0; limit < jui_limit_count; limit++) {
        uint32_t bit = 1u << limit;
        if ((engine->frame.losses & ~notice->told & bit) != 0 && send_loss(engine, limit)) {
            notice->told |= bit;
        }
    }
}

void jui_engine_signs_unknown(JuiEngine *engine, uint32_t node, const uint32_t *signs, uint32_t count) {
    JuiNotice *notice = &engine->notices[engine->surface < jui_surface_cap ? engine->surface : 0];
    if (count == 0 || engine->surface >= jui_surface_cap || (notice->told & signs_told) != 0) {
        return;
    }
    Message message = {{0}, 0};
    put_number(&message, "Signs no font has: ", count, 1);
    for (uint32_t i = 0; i < count && i < signs_named; i++) {
        put_number(&message, i == 0 ? ", first U+" : " U+", signs[i], sign_least);
    }
    uint32_t row = node < engine->frame.nodes ? engine->frame.row[node] : jui_row_none;
    notice->told |= send(engine, row, &message) ? signs_told : 0;
}

void jui_engine_pictures_left(JuiEngine *engine, uint32_t draw, uint32_t shown) {
    jui_frame_refuse(&engine->frame, jui_limit_pictures, shown, engine->frame.draws[draw].node);
    if (engine->surface < jui_surface_cap) {
        tell(engine, &engine->notices[engine->surface]);
    }
}

__attribute__((noinline)) JuiBytes notice_words(uint32_t said) {
    uint32_t length = 0;
    while (words[said][length] != 0) {
        length++;
    }
    return (JuiBytes){words[said], length};
}

static uint32_t line_of(const JuiNotice *notice) {
    return notice->said != jui_said_changed ? notice->said : jui_said_nothing;
}

static JuiBytes words_of(const JuiEngine *engine) {
    return notice_words(line_of(&engine->notices[engine->surface]));
}

static SdkSize words_size(const JuiEngine *engine) {
    uint32_t margin = sdk_token(sdk_token_gap) * halves;
    uint32_t width = sdk_width(engine->viewport);
    return jui_host_text_size(words_of(engine), sdk_style_caption, width > margin ? width - margin : width);
}

void notice_open(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    if (engine->notice_height == 0) {
        return;
    }
    JuiBytes said = words_of(engine);
    memcpy(frame->text + jui_text_unread, said.bytes, said.length);
    frame->a11y_rows.count = 1;
    frame->a11y_rows.rows[0] = (JuiA11yRow){.row = notice_row,
                                            .role = sdk_role_status,
                                            .flags = sdk_a11y_live_polite,
                                            .text_offset = jui_text_unread,
                                            .text_length = conv_at_most_u16(said.length),
                                            .point = sdk_point(0, sdk_height(engine->viewport)),
                                            .size = sdk_size(sdk_width(engine->viewport), engine->notice_height)};
}

static void leave_room(JuiFrame *frame) {
    if (frame->draw_count > jui_draw_cap - notice_draws) {
        jui_frame_refuse(frame, jui_limit_draws, jui_draw_cap, 0);
        frame->draw_count = jui_draw_cap - notice_draws;
    }
}

void notice_draw(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    if (engine->notice_height == 0) {
        return;
    }
    SdkSize size = words_size(engine);
    uint32_t width = sdk_width(engine->viewport);
    SdkPoint corner = sdk_point(0, sdk_height(engine->viewport));
    uint32_t left = (width - parts_min(sdk_width(size), width)) / halves;
    leave_room(frame);
    jui_motion_way(engine, 0, jui_motion_full);
    sdk_rect(corner, sdk_size(width, engine->notice_height), sdk_box_surface);
    sdk_rect(corner, sdk_size(width, sdk_token(sdk_token_divider_thickness)), sdk_box_divider);
    sdk_rect(corner + sdk_point(left, sdk_token(sdk_token_gap) / halves), size, sdk_style_caption);
    JuiDraw *text = &frame->draws[frame->draw_count - 1];
    text->kind = jui_draw_text;
    text->text_offset = jui_text_unread;
    text->text_length = words_of(engine).length;
}

static void place(JuiEngine *engine, bool shown) {
    uint32_t whole = sdk_height(jui_frame_window(engine));
    uint32_t wanted = shown ? sdk_height(words_size(engine)) + sdk_token(sdk_token_gap) : 0;
    uint32_t height = parts_min(wanted, whole);
    if (height != engine->notice_height) {
        engine->focus.caret_reveal = jui_reveal_field;
    }
    engine->notice_height = height;
    engine->viewport = sdk_size(sdk_width(engine->viewport), whole - height);
}

void notice_place(JuiEngine *engine) {
    if (engine->surface < jui_surface_cap && !engine->drag.held) {
        place(engine, engine->notices[engine->surface].shown);
    }
}

static bool lost(JuiEngine *engine, JuiNotice *notice) {
    bool whole = !notice->shown || notice->trying;
    notice->times += notice->shown ? 0 : 1;
    notice->shown = true;
    notice->trying = false;
    notice->revision = engine->content_revision;
    return whole;
}

static bool fits(JuiEngine *engine, JuiNotice *notice) {
    bool again = notice->shown && !notice->trying && notice->times < returns_most && notice->revision != engine->content_revision;
    if (notice->trying) {
        notice->told = 0;
        notice->shown = false;
    }
    notice->trying = again;
    notice->revision = engine->content_revision;
    return again;
}

static void say_waiting(JuiEngine *engine) {
    if (engine->say_next != jui_said_nothing) {
        jui_frame_say(engine, jui_row_none, engine->say_next);
        engine->say_next = jui_said_nothing;
    }
    engine->frame.losses |= unsent(engine) ? 1u << jui_limit_action : 0;
}

bool notice_turns(JuiEngine *engine) {
    if (engine->surface >= jui_surface_cap) {
        return false;
    }
    JuiNotice *notice = &engine->notices[engine->surface];
    say_waiting(engine);
    tell(engine, notice);
    if (engine->drag.held) {
        return false;
    }
    bool missing = notice->incomplete || notice->refused || line_of(notice) != jui_said_nothing || (engine->frame.losses & shown_limits) != 0;
    bool turns = missing ? lost(engine, notice) : fits(engine, notice);
    if (turns) {
        place(engine, !notice->trying);
    }
    return turns;
}

void notice_incomplete(JuiEngine *engine, const RecordsHeader *header, JuiApplyStatus status) {
    static const uint32_t content = 1u << records_kind_component | 1u << records_kind_property | 1u << records_kind_children |
                                    1u << records_kind_data_write | 1u << records_kind_log_append;
    uint32_t surface = 0;
    if (status != jui_apply_full || (content >> header->kind & 1u) == 0) {
        return;
    }
    memcpy(&surface, header + 1, sizeof surface);
    if (surface < jui_surface_cap) {
        engine->notices[surface].incomplete = true;
    }
}

JuiApplyStatus notice_refused(JuiEngine *engine, const RecordsError *record) {
    if (record->surface < jui_surface_cap) {
        engine->notices[record->surface].refused = record->code != 0;
    }
    return jui_apply_ok;
}

void notice_window(JuiEngine *engine, SdkSize viewport) {
    SdkSize was = jui_frame_window(engine);
    if (viewport == was) {
        return;
    }
    engine->focus.caret_reveal = sdk_width(viewport) != sdk_width(was) ? jui_reveal_turn : jui_reveal_field;
    engine->viewport = viewport;
    engine->notice_height = 0;
    engine->press.turned = true;
    if (engine->surface < jui_surface_cap) {
        engine->notices[engine->surface].times = 0;
        engine->notices[engine->surface].revision = 0;
    }
}

__attribute__((minsize)) void notice_forget(JuiEngine *engine, uint32_t surface) {
    if (surface < jui_surface_cap) {
        memset(&engine->notices[surface], 0, sizeof engine->notices[surface]);
    }
    if (surface == engine->surface) {
        place(engine, false);
    }
}

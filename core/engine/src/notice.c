#include "parts.h"

#include <string.h>

#include "core/frame/refuse.h"
#include "core/host/host.h"

enum {
    message_bytes = 80,
    decimal = 10,
    halves = 2,
    returns_most = 2,
    notice_row = 0x7fffffff,
    notice_draws = 3,
    shown_limits = (1 << jui_limit_shown) - 1
};

static const uint8_t words[jui_said_count][jui_notice_text_bytes] = {"Some content is not shown", "Not sent: too much text", "The last step may be lost",
                                                                     "Not sent: the page has just changed"};

static const char limit_names[] = "components\0drawn parts\0bytes of text\0values\0chart points\0controls\0scroll areas\0overlays\0"
                                  "accessible parts\0named fields\0descriptions\0check messages\0bytes in an action\0shortcuts\0marks of a kind\0pictures";

typedef struct {
    uint8_t bytes[message_bytes];
    uint32_t length;
} Message;

static void put(Message *message, const char *text) {
    for (uint32_t i = 0; text[i] != 0; i++) {
        memcpy(message->bytes + message->length, text + i, 1);
        message->length++;
    }
}

static void put_number(Message *message, uint32_t number) {
    static const uint8_t digits[] = "0123456789";
    uint32_t unit = 1;
    while (number / unit >= decimal) {
        unit *= decimal;
    }
    for (; unit > 0; unit /= decimal) {
        message->bytes[message->length] = digits[number / unit % decimal];
        message->length++;
    }
}

static bool send(JuiEngine *engine, uint32_t limit) {
    const JuiLoss *loss = &engine->frame.loss[limit];
    uint32_t component = loss->row != jui_row_none ? jui_component_slot_id(&engine->tables, loss->row) : RECORDS_NONE;
    const char *name = limit_names;
    for (uint32_t i = 0; i < limit; i++) {
        name += strlen(name) + 1;
    }
    Message message = {{0}, 0};
    put(&message, "At most ");
    put_number(&message, loss->cap);
    put(&message, " ");
    put(&message, name);
    put(&message, limit == jui_limit_action ? "; it is not sent" : " in a frame; the rest is left out");
    return parts_error(engine, (ErrorPlace){records_code_validation_failed, engine->surface, component}, (JuiBytes){message.bytes, message.length});
}

static void tell(JuiEngine *engine, JuiNotice *notice) {
    for (uint32_t limit = 0; limit < jui_limit_count; limit++) {
        uint32_t bit = 1u << limit;
        if ((engine->frame.losses & ~notice->told & bit) != 0 && send(engine, limit)) {
            notice->told |= bit;
        }
    }
}

void jui_engine_pictures_left(JuiEngine *engine, uint32_t draw, uint32_t shown) {
    jui_frame_refuse(&engine->frame, jui_limit_pictures, shown, engine->frame.draws[draw].node);
    if (engine->surface < jui_surface_cap) {
        tell(engine, &engine->notices[engine->surface]);
    }
}

JuiBytes notice_words(uint32_t said) {
    uint32_t length = 0;
    while (words[said][length] != 0) {
        length++;
    }
    return (JuiBytes){words[said], length};
}

static JuiBytes words_of(const JuiEngine *engine) {
    return notice_words(engine->notices[engine->surface].said);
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
                                            .text_length = said.length,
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
    frame->current = 0;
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
    engine->focus.caret_reveal = engine->focus.caret_reveal || height != engine->notice_height;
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
    bool too_long = engine->notices[engine->surface].said == jui_said_too_long;
    engine->frame.losses |= too_long ? 1u << jui_limit_action : 0;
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
    bool missing = notice->incomplete || notice->refused || notice->said != jui_said_nothing || (engine->frame.losses & shown_limits) != 0;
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
    if (viewport == jui_frame_window(engine)) {
        return;
    }
    engine->focus.caret_reveal = true;
    engine->viewport = viewport;
    engine->notice_height = 0;
    if (engine->surface < jui_surface_cap) {
        engine->notices[engine->surface].times = 0;
        engine->notices[engine->surface].revision = 0;
    }
}

void notice_forget(JuiEngine *engine, uint32_t surface) {
    if (surface < jui_surface_cap) {
        memset(&engine->notices[surface], 0, sizeof engine->notices[surface]);
    }
    if (surface == engine->surface) {
        place(engine, false);
    }
}

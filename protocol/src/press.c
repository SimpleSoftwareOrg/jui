#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"
#include "rt/conv.h"

enum { session_digits = 16, press_shortest = 18, press_longest = 27, base_ten = 10, base_sixteen = 16 };

typedef struct {
    uint64_t session;
    uint32_t input;
} PressName;

void protocol_press_session(Protocol *protocol, uint64_t number) {
    protocol->press.session = number;
    protocol->press.numbered = number != 0;
}

bool page_gone(const Protocol *protocol, uint32_t surface, uint32_t seen) {
    uint32_t now = protocol->outbox.sequence;
    return surface < records_cap_surface && now - seen > now - protocol->surfaces.emptied_at[surface];
}

static void keep_unsent(ProtocolPress *press, uint32_t sequence) {
    bool named = sequence != 0 && press->unsent_count < protocol_unsent_cap;
    press->lost = press->lost || !named;
    if (named) {
        press->unsent[press->unsent_count] = sequence;
        press->unsent_count++;
    }
}

static bool action_lost(Protocol *protocol, const uint8_t *record) {
    RecordsAction action;
    memcpy(&action, record, sizeof action);
    if (!page_gone(protocol, action.surface, action.seen)) {
        return false;
    }
    keep_unsent(&protocol->press, action.header.sequence);
    protocol->action_metadata.held = false;
    return true;
}

static bool error_late(const Protocol *protocol, const uint8_t *record) {
    RecordsError error;
    memcpy(&error, record, sizeof error);
    return page_gone(protocol, error.surface, error.header.cause);
}

bool record_late(Protocol *protocol, const uint8_t *record, uint32_t kind) {
    if (kind == records_kind_action) {
        return action_lost(protocol, record);
    }
    return kind == records_kind_error && error_late(protocol, record);
}

void press_tell(Protocol *protocol) {
    ProtocolPress *press = &protocol->press;
    uint32_t told = 0;
    while (told < press->unsent_count && press_unsent(protocol, press->unsent[told])) {
        told++;
    }
    press->unsent_count -= told;
    memmove(press->unsent, &press->unsent[told], press->unsent_count * sizeof press->unsent[0]);
    protocol->press.lost = protocol->press.lost && !protocol_act_lost(protocol);
}

void press_sent(Protocol *protocol, uint32_t input) {
    bool newer = !protocol->press.sent || input - protocol->press.newest <= INT32_MAX;
    protocol->press.newest = newer ? input : protocol->press.newest;
    protocol->press.sent = protocol->press.numbered;
}

static uint32_t digit_of(uint8_t byte) {
    if (byte >= '0' && byte <= '9') {
        return (uint32_t)byte - '0';
    }
    return byte >= 'a' && byte <= 'f' ? (uint32_t)byte - 'a' + base_ten : base_sixteen;
}

static bool digits_read(const uint8_t *bytes, uint32_t length, uint32_t base, uint64_t *value) {
    bool whole = true;
    *value = 0;
    for (uint32_t i = 0; i < length; i++) {
        uint32_t digit = digit_of(bytes[i]);
        whole = whole && digit < base;
        *value = *value * base + digit;
    }
    return whole;
}

static bool name_read(const JsonEvent *event, PressName *name) {
    if (event->kind != json_event_string || event->length < press_shortest || event->length > press_longest || event->text[session_digits] != '-') {
        return false;
    }
    const uint8_t *input = event->text + session_digits + 1;
    uint32_t digits = event->length - session_digits - 1;
    bool plain = digits == 1 || input[0] != '0';
    uint64_t number = 0;
    bool whole = digits_read(event->text, session_digits, base_sixteen, &name->session) && digits_read(input, digits, base_ten, &number);
    name->input = conv_low_u32(number);
    return plain && whole && number <= UINT32_MAX;
}

uint32_t press_answered(Protocol *protocol, const JsonEvent *event) {
    const ProtocolPress *press = &protocol->press;
    PressName name = {0, 0};
    if (!name_read(event, &name)) {
        return protocol_fail(protocol, records_code_validation_failed, "press must be the number that came with an action");
    }
    protocol->message.answered = true;
    protocol->message.answered_input = name.input;
    bool future = press->newest - name.input > INT32_MAX;
    protocol->message.ignored = !press->sent || name.session != press->session || future;
    return 0;
}

uint32_t press_commit(Protocol *protocol) {
    static const char press_path[] = "/press";
    if (!protocol->message.answered) {
        ProtocolText path = {(const uint8_t *)press_path, sizeof press_path - 1};
        return protocol_fail_at(protocol, records_code_validation_failed, "press is required", &path);
    }
    if (protocol->message.ignored) {
        return 0;
    }
    RecordsAnswered *record = outbox_start(&protocol->outbox, records_kind_answered);
    if (record == NULL) {
        return outbox_full(protocol);
    }
    record->input = protocol->message.answered_input;
    return outbox_finish(&protocol->outbox) ? 0 : outbox_full(protocol);
}

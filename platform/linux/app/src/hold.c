#include "hold.h"

#include <string.h>

#include "core/sdk/sdk.h"
#include "records/records.h"

static const uint64_t hold_micros = 1000000;

static bool is_focused(const AccessTree *tree, uint32_t identity) {
    const AccessNode *focused = access_focused(tree);
    return focused != NULL && focused->identity == identity;
}

static bool takes_text(const AccessTree *tree, uint32_t identity) {
    const AccessNode *node = access_node(tree, identity);
    return node != NULL && is_focused(tree, identity) && node->role == sdk_role_textbox &&
           (node->flags & (sdk_a11y_read_only | sdk_a11y_disabled)) == 0;
}

static void release(AppHold *hold) {
    memset(hold, 0, sizeof *hold);
}

static enum app_hold_step wait_for_tree(AppHold *hold, uint64_t now) {
    if (hold->timed_out) {
        return app_hold_free;
    }
    hold->until = now + hold_micros;
    return app_hold_wait;
}

bool app_hold_take(AppHold *hold, const AtspiRequest *request, const AccessTree *tree, uint64_t now) {
    bool typing = request->action == records_a11y_set_value && request->text_length < sizeof hold->text;
    bool timed_out = hold->timed_out;
    release(hold);
    hold->timed_out = timed_out;
    if ((!typing && request->action != records_a11y_activate) || access_node(tree, request->identity) == NULL) {
        return false;
    }
    hold->until = now + hold_micros;
    hold->identity = request->identity;
    hold->typing = typing;
    if (typing) {
        hold->length = request->text_length;
        memcpy(hold->text, request->text, hold->length);
    }
    return !typing || !is_focused(tree, hold->identity);
}

enum app_hold_step app_hold_next(AppHold *hold, const AccessTree *tree, bool current, uint64_t now) {
    if (current) {
        hold->timed_out = false;
    }
    if (hold->until != 0 && current && hold->typing && takes_text(tree, hold->identity)) {
        return app_hold_type;
    }
    if (hold->until != 0 && now < hold->until && (!current || hold->typing)) {
        return app_hold_wait;
    }
    if (hold->until == 0) {
        return current ? app_hold_free : wait_for_tree(hold, now);
    }
    release(hold);
    hold->timed_out = !current;
    return app_hold_free;
}

void app_hold_typed(AppHold *hold, uint64_t now) {
    release(hold);
    hold->until = now + hold_micros;
}

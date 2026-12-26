#ifndef JUI_PLATFORM_ANDROID_LIFECYCLE_LIFECYCLE_H
#define JUI_PLATFORM_ANDROID_LIFECYCLE_LIFECYCLE_H

#include <stdbool.h>
#include <stdint.h>

enum lifecycle_kind {
    lifecycle_started = 1,
    lifecycle_resumed = 2,
    lifecycle_paused = 3,
    lifecycle_stopped = 4,
    lifecycle_window_made = 5,
    lifecycle_window_resized = 6,
    lifecycle_window_lost = 7,
    lifecycle_focus_gained = 8,
    lifecycle_focus_lost = 9,
    lifecycle_redraw = 10,
    lifecycle_finished = 11,
    lifecycle_kind_count = 12
};

enum lifecycle_order {
    lifecycle_order_release = 1,
    lifecycle_order_attach = 2,
    lifecycle_order_draw = 4,
    lifecycle_order_quit = 8
};

enum lifecycle_limits { lifecycle_mailbox_cap = 64 };

struct lifecycle_event {
    uint32_t kind;
    uint32_t width;
    uint32_t height;
};

struct lifecycle_state {
    bool started;
    bool resumed;
    bool focused;
    bool attached;
    bool finished;
    uint32_t width;
    uint32_t height;
    uint32_t attaches;
    uint32_t releases;
    uint32_t refused;
};

struct lifecycle_mailbox {
    struct lifecycle_event events[lifecycle_mailbox_cap];
    uint32_t head;
    uint32_t count;
    uint32_t dropped;
};

static inline void lifecycle_reset(struct lifecycle_state *state) {
    *state = (struct lifecycle_state){0};
}

uint32_t lifecycle_apply(struct lifecycle_state *state, const struct lifecycle_event *event);

static inline bool lifecycle_balanced(const struct lifecycle_state *state) {
    return state->attaches - state->releases == (state->attached ? 1u : 0u);
}

static inline void lifecycle_mailbox_reset(struct lifecycle_mailbox *mailbox) {
    *mailbox = (struct lifecycle_mailbox){0};
}
bool lifecycle_post(struct lifecycle_mailbox *mailbox, const struct lifecycle_event *event);
bool lifecycle_take(struct lifecycle_mailbox *mailbox, struct lifecycle_event *event);

#endif

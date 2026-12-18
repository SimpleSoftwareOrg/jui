#include "platform/android/lifecycle/lifecycle.h"

void lifecycle_reset(struct lifecycle_state *state) {
    *state = (struct lifecycle_state){0};
}

static uint32_t refuse(struct lifecycle_state *state) {
    state->refused++;
    return 0;
}

static uint32_t release(struct lifecycle_state *state) {
    if (!state->attached) {
        return 0;
    }
    state->attached = false;
    state->releases++;
    return lifecycle_order_release;
}

static uint32_t attach(struct lifecycle_state *state, const struct lifecycle_event *event) {
    if (event->width == 0 || event->height == 0) {
        return release(state) | refuse(state);
    }
    uint32_t orders = release(state);
    state->attached = true;
    state->attaches++;
    state->width = event->width;
    state->height = event->height;
    return orders | lifecycle_order_attach;
}

static uint32_t window_made(struct lifecycle_state *state, const struct lifecycle_event *event) {
    if (state->attached) {
        (void)refuse(state);
    }
    return attach(state, event);
}

static uint32_t window_resized(struct lifecycle_state *state, const struct lifecycle_event *event) {
    if (!state->attached) {
        return refuse(state);
    }
    if (event->width == state->width && event->height == state->height) {
        return 0;
    }
    return attach(state, event);
}

static uint32_t window_lost(struct lifecycle_state *state) {
    if (!state->attached) {
        return refuse(state);
    }
    return release(state);
}

static uint32_t finish(struct lifecycle_state *state) {
    state->finished = true;
    state->started = false;
    state->resumed = false;
    return release(state) | lifecycle_order_quit;
}

static uint32_t flags(struct lifecycle_state *state, uint32_t kind) {
    if (kind == lifecycle_started || kind == lifecycle_stopped) {
        state->started = kind == lifecycle_started;
    } else if (kind == lifecycle_resumed || kind == lifecycle_paused) {
        state->resumed = kind == lifecycle_resumed;
    } else if (kind == lifecycle_focus_gained || kind == lifecycle_focus_lost) {
        state->focused = kind == lifecycle_focus_gained;
    } else if (kind != lifecycle_redraw) {
        return refuse(state);
    }
    return 0;
}

static uint32_t dispatch(struct lifecycle_state *state, const struct lifecycle_event *event) {
    switch (event->kind) {
    case lifecycle_window_made:
        return window_made(state, event);
    case lifecycle_window_resized:
        return window_resized(state, event);
    case lifecycle_window_lost:
        return window_lost(state);
    case lifecycle_finished:
        return finish(state);
    default:
        return flags(state, event->kind);
    }
}

uint32_t lifecycle_apply(struct lifecycle_state *state, const struct lifecycle_event *event) {
    if (state->finished) {
        return refuse(state);
    }
    uint32_t orders = dispatch(state, event);
    if (state->attached && state->started) {
        orders |= lifecycle_order_draw;
    }
    return orders;
}

bool lifecycle_balanced(const struct lifecycle_state *state) {
    return state->attaches - state->releases == (state->attached ? 1u : 0u);
}

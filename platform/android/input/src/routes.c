#include <string.h>

#include "platform/android/input/input.h"

static uint32_t clamp(uint32_t length) {
    return length < input_route_bytes ? length : (uint32_t)input_route_bytes;
}

static void drop_oldest(struct input_routes *routes) {
    memcpy(routes->base, routes->text[0], routes->lengths[0]);
    routes->base_length = routes->lengths[0];
    memmove(routes->text[0], routes->text[1], (input_route_depth - 1u) * sizeof routes->text[0]);
    memmove(routes->lengths, routes->lengths + 1, (input_route_depth - 1u) * sizeof routes->lengths[0]);
    routes->count--;
}

static void store(uint8_t *slot, uint32_t *slot_length, const uint8_t *text, uint32_t length) {
    *slot_length = clamp(length);
    memcpy(slot, text, *slot_length);
}

void input_route_changed(struct input_routes *routes, uint32_t how, const uint8_t *text, uint32_t length) {
    if (how == input_route_pop) {
        routes->count -= routes->count > 0 ? 1u : 0u;
        return;
    }
    bool replace = how == input_route_replace;
    if (replace && routes->count == 0) {
        store(routes->base, &routes->base_length, text, length);
        return;
    }
    if (!replace && routes->count == input_route_depth) {
        drop_oldest(routes);
    }
    uint32_t slot = replace ? routes->count - 1u : routes->count;
    store(routes->text[slot], &routes->lengths[slot], text, length);
    routes->count += replace ? 0u : 1u;
}

bool input_route_back(struct input_routes *routes, struct input_inbox *inbox, uint64_t time) {
    if (routes->count == 0) {
        return false;
    }
    routes->count--;
    bool first = routes->count == 0;
    const uint8_t *text = first ? routes->base : routes->text[routes->count - 1u];
    uint32_t length = first ? routes->base_length : routes->lengths[routes->count - 1u];
    (void)input_write_route(inbox, time, text, length);
    return true;
}

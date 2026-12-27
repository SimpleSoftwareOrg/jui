#include "route.h"

#include <string.h>

bool route_matches(const JuiRouteEntry *entry, const RouteMatch *match) {
    bool state = (match->states >> entry->state & 1u) != 0;
    bool place = (match->surface == route_any || entry->surface == match->surface) &&
                 (match->scope == route_any || entry->scope == match->scope);
    bool named = (match->serial == 0 || entry->serial == match->serial) && (match->key == 0 || entry->key == match->key);
    return state && place && named;
}

__attribute__((minsize)) JuiRouteEntry *route_pick(JuiRouteBook *book, const RouteMatch *match) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        if (route_matches(&book->entries[i], match)) {
            return &book->entries[i];
        }
    }
    return NULL;
}

void route_sweep(JuiRouteBook *book, const RouteMatch *match, uint32_t next) {
    for (uint32_t i = 0; i < jui_route_call_cap; i++) {
        book->entries[i].state = route_matches(&book->entries[i], match) ? next : book->entries[i].state;
    }
}

JuiRouteError *route_keep_error_raw(JuiRouteBook *book, uint32_t surface, const uint8_t *bytes, uint32_t length) {
    if (book->error_used >= jui_route_error_cap) {
        return NULL;
    }
    JuiRouteError *error = &book->errors[book->error_used];
    error->code = records_code_expression_error;
    error->surface = surface;
    error->ident_length = 0;
    error->message_length = length < jui_route_message_bytes ? length : jui_route_message_bytes;
    if (error->message_length > 0) {
        memcpy(error->message, bytes, error->message_length);
    }
    book->error_used++;
    return error;
}

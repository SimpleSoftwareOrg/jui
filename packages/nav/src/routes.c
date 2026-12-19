#include "parts.h"

enum {
    text_navigate,
    text_back,
    text_route_path,
    text_stack_path,
    text_replace,
    text_route
};

const char *const nav_texts[nav_text_total] = {"navigate", "back", "/nav/route", "/nav/stack", "replace", "route"};

static uint32_t navigate(SdkNode node) {
    uint32_t route = sdk_model(text_route_path);
    if (sdk_number(node, sdk_argument(text_replace)) == 0) {
        sdk_list_push(node, sdk_model(text_stack_path), route);
    }
    sdk_write_text(node, route, sdk_argument(text_route));
    return 1;
}

static uint32_t back(SdkNode node) {
    return sdk_list_pop(node, sdk_model(text_stack_path), sdk_model(text_route_path));
}

uint32_t nav_host_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_key || argument != sdk_key_escape) {
        return 0;
    }
    return back(node);
}

const SdkFunction nav_calls[nav_call_total] = {{text_navigate, navigate}, {text_back, back}};

void nav_go(SdkNode item) {
    uint32_t route = sdk_model(text_route_path);
    if (sdk_text_length(item, nav_nav_item_route) == 0 || sdk_text_hash(item, route) == sdk_text_hash(item, nav_nav_item_route)) {
        return;
    }
    if (sdk_text_length(item, route) > 0) {
        sdk_list_push(item, sdk_model(text_stack_path), route);
    }
    sdk_write_text(item, route, nav_nav_item_route);
}

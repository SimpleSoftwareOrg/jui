#include "internal.h"

#include <stddef.h>

enum {
    prime = 1000003,
    second = 1,
    third = 2,
    fourth = 3,
    part = 4
};

#define LAYOUT_SIGN(text, place) ((uint64_t)((place) < sizeof(text) ? (text)[(place) < sizeof(text) ? (place) : 0] : 0))
#define LAYOUT_PAIR(text, place) (LAYOUT_SIGN(text, place) * prime + LAYOUT_SIGN(text, (place) + second))
#define LAYOUT_PART(text, place) (LAYOUT_PAIR(text, place) * prime * prime + LAYOUT_PAIR(text, (place) + third))
#define LAYOUT_NEXT(hash, text, place) ((hash) * prime * prime * prime * prime + LAYOUT_PART(text, (place) * part))
#define LAYOUT_HALF(text) (LAYOUT_NEXT(LAYOUT_NEXT(LAYOUT_PART(text, 0), text, second), text, third))
#define LAYOUT_NAME(text) (LAYOUT_NEXT(LAYOUT_NEXT(LAYOUT_NEXT(LAYOUT_HALF(text), text, fourth), text, part), text, part + second))
#define LAYOUT_PLACE(offset, size) (((uint64_t)(offset) * prime + (size)) * prime + second)
#define LAYOUT_SIZE(member) (sizeof(((JuiSnapshotState *)0)->member))
#define LAYOUT_MEMBER(text, member) (LAYOUT_NAME(text) * LAYOUT_PLACE(offsetof(JuiSnapshotState, member), LAYOUT_SIZE(member)))
#define LAYOUT_ITEM(text, type) (LAYOUT_NAME(text) * LAYOUT_PLACE(0, sizeof(type)))

const uint64_t jui_snapshot_layout_hash =
    LAYOUT_MEMBER("layout_hash", layout_hash) +
    LAYOUT_MEMBER("records", records) +
    LAYOUT_MEMBER("sequence", sequence) +
    LAYOUT_MEMBER("surface", surface) +
    LAYOUT_MEMBER("focus_slot", focus_slot) +
    LAYOUT_MEMBER("focus_item", focus_item) +
    LAYOUT_MEMBER("focus_list", focus_list) +
    LAYOUT_MEMBER("focus_index", focus_index) +
    LAYOUT_MEMBER("caret", caret) +
    LAYOUT_MEMBER("anchor", anchor) +
    LAYOUT_MEMBER("cut_slot", cut_slot) +
    LAYOUT_MEMBER("cut_item", cut_item) +
    LAYOUT_MEMBER("cut_text", cut_text) +
    LAYOUT_MEMBER("keyboard", keyboard) +
    LAYOUT_MEMBER("caret_reveal", caret_reveal) +
    LAYOUT_MEMBER("hover_slot", hover_slot) +
    LAYOUT_MEMBER("hover_item", hover_item) +
    LAYOUT_MEMBER("hover_at", hover_at) +
    LAYOUT_MEMBER("input_cause", input_cause) +
    LAYOUT_MEMBER("outbox_sequence", outbox_sequence) +
    LAYOUT_MEMBER("windows_asked", windows_asked) +
    LAYOUT_MEMBER("rows", rows) +
    LAYOUT_MEMBER("local_bytes", local_bytes) +
    LAYOUT_MEMBER("item_state_count", item_state_count) +
    LAYOUT_MEMBER("item_state_dropped", item_state_dropped) +
    LAYOUT_MEMBER("said", said) +
    LAYOUT_MEMBER("say_next", say_next) +
    LAYOUT_MEMBER("refused", refused) +
    LAYOUT_MEMBER("told_bytes", told_bytes) +
    LAYOUT_MEMBER("windows", windows) +
    LAYOUT_MEMBER("scope_count", scope_count) +
    LAYOUT_MEMBER("gutter_count", gutter_count) +
    LAYOUT_MEMBER("gutters", gutters) +
    LAYOUT_MEMBER("drag", drag) +
    LAYOUT_MEMBER("clock", clock) +
    LAYOUT_MEMBER("packages", packages) +
    LAYOUT_MEMBER("tab_pending", tab_pending) +
    LAYOUT_MEMBER("focus_order", focus_order) +
    LAYOUT_MEMBER("press", press) +
    LAYOUT_MEMBER("acted", acted) +
    LAYOUT_MEMBER("meant", meant) +
    LAYOUT_MEMBER("history", history) +
    LAYOUT_MEMBER("theme", theme) +
    LAYOUT_MEMBER("move_count", move_count) +
    LAYOUT_MEMBER("open_count", open_count) +
    LAYOUT_MEMBER("kept_lengths", kept_lengths) +
    LAYOUT_MEMBER("await_count", await_count) +
    LAYOUT_MEMBER("sent_surfaces", sent_surfaces) +
    LAYOUT_ITEM("state", JuiSnapshotState) +
    LAYOUT_ITEM("move", JuiMotionKept) +
    LAYOUT_ITEM("open overlay", JuiOpenOverlay) +
    LAYOUT_ITEM("press effect", JuiPressEffect) +
    LAYOUT_ITEM("scope", JuiScope) +
    LAYOUT_ITEM("item state", JuiSnapshotItemState) +
    LAYOUT_ITEM("row", JuiSnapshotRow) +
    LAYOUT_ITEM("change", JuiChange) +
    LAYOUT_ITEM("typed", JuiTyped) +
    LAYOUT_ITEM("local text", SnapshotLocal) +
    LAYOUT_ITEM("await", JuiAwait) +
    LAYOUT_ITEM("kept word of an item", uint32_t) +
    LAYOUT_ITEM("route entry", SnapshotRoute) +
    LAYOUT_ITEM("route book", SnapshotRoutes) +
    LAYOUT_ITEM("route error", JuiRouteError) +
    LAYOUT_NAME("values in one entry");

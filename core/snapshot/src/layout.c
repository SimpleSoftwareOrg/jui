#include "internal.h"

#include <stddef.h>

enum {
    prime = 1000003,
    second = 1,
    shift_hi = 31,
    shift_top = 62,
    byte_00 = 0, byte_01, byte_02, byte_03, byte_04, byte_05, byte_06, byte_07,
    byte_08, byte_09, byte_10, byte_11, byte_12, byte_13, byte_14, byte_15,
    byte_16, byte_17, byte_18, byte_19
};
enum {
    tag_window = 1,
    tag_history, tag_theme, tag_row, tag_item_state, tag_item_head, tag_anchor,
    tag_place, tag_shift, tag_pan, tag_gutter, tag_focus, tag_drag, tag_press,
    tag_meant, tag_scope, tag_open_overlay, tag_press_effect, tag_draw, tag_motion_kept,
    tag_change, tag_typed_field, tag_typed, tag_await, tag_told, tag_route_error,
    tag_route_entry, tag_local, tag_route, tag_route_book
};
enum {
    pow_00_lo = 0x1fe4260b, pow_00_hi = 0xdc9bda4, pow_00_top = 0x3,
    pow_01_lo = 0x66c98499, pow_01_hi = 0x1899e55b, pow_01_top = 0x2,
    pow_02_lo = 0x391775f3, pow_02_hi = 0x6f670eda, pow_02_top = 0x1,
    pow_03_lo = 0x51357a91, pow_03_hi = 0x7ea79284, pow_03_top = 0x2,
    pow_04_lo = 0x5826749b, pow_04_hi = 0x2061328b,
    pow_05_lo = 0x6452fac9, pow_05_hi = 0x60a400e1, pow_05_top = 0x3,
    pow_06_lo = 0x70d4bc03, pow_06_hi = 0x6b1dc719, pow_06_top = 0x1,
    pow_07_lo = 0x47876341, pow_07_hi = 0x3d36b827,
    pow_08_lo = 0x530c962b, pow_08_hi = 0x318f8490, pow_08_top = 0x1,
    pow_09_lo = 0x1c43a1f9, pow_09_hi = 0x1b7316d6, pow_09_top = 0x1,
    pow_10_lo = 0x562d7d13, pow_10_hi = 0x1dde11b7, pow_10_top = 0x3,
    pow_11_lo = 0x50d3b4f1, pow_11_hi = 0x322ba61b, pow_11_top = 0x3,
    pow_12_lo = 0x48c69abb, pow_12_hi = 0x4429ce23,
    pow_13_lo = 0x4522a29, pow_13_hi = 0x11362742, pow_13_top = 0x1,
    pow_14_lo = 0x325d4923, pow_14_hi = 0x64e4172b,
    pow_15_lo = 0x6d9f9fa1, pow_15_hi = 0x2886797d,
    pow_16_lo = 0x3fdf924b, pow_16_hi = 0x66baf03e, pow_16_top = 0x2,
    pow_17_lo = 0x103e4359, pow_17_hi = 0x2f303dae, pow_17_top = 0x2,
    pow_18_lo = 0x6662b033, pow_18_hi = 0x1128411f, pow_18_top = 0x3,
    pow_19_lo = 0x5af15351, pow_19_hi = 0x4af1cec, pow_19_top = 0x3
};

#define LAYOUT_PAD(text) text "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
#define LAYOUT_AT_00(text) (LAYOUT_PAD(text)[byte_00] * (((uint64_t)pow_00_top << shift_top) | (((uint64_t)pow_00_hi << shift_hi) | (uint64_t)pow_00_lo)))
#define LAYOUT_AT_01(text) (LAYOUT_PAD(text)[byte_01] * (((uint64_t)pow_01_top << shift_top) | (((uint64_t)pow_01_hi << shift_hi) | (uint64_t)pow_01_lo)))
#define LAYOUT_AT_02(text) (LAYOUT_PAD(text)[byte_02] * (((uint64_t)pow_02_top << shift_top) | (((uint64_t)pow_02_hi << shift_hi) | (uint64_t)pow_02_lo)))
#define LAYOUT_AT_03(text) (LAYOUT_PAD(text)[byte_03] * (((uint64_t)pow_03_top << shift_top) | (((uint64_t)pow_03_hi << shift_hi) | (uint64_t)pow_03_lo)))
#define LAYOUT_AT_04(text) (LAYOUT_PAD(text)[byte_04] * (((uint64_t)pow_04_hi << shift_hi) | (uint64_t)pow_04_lo))
#define LAYOUT_AT_05(text) (LAYOUT_PAD(text)[byte_05] * (((uint64_t)pow_05_top << shift_top) | (((uint64_t)pow_05_hi << shift_hi) | (uint64_t)pow_05_lo)))
#define LAYOUT_AT_06(text) (LAYOUT_PAD(text)[byte_06] * (((uint64_t)pow_06_top << shift_top) | (((uint64_t)pow_06_hi << shift_hi) | (uint64_t)pow_06_lo)))
#define LAYOUT_AT_07(text) (LAYOUT_PAD(text)[byte_07] * (((uint64_t)pow_07_hi << shift_hi) | (uint64_t)pow_07_lo))
#define LAYOUT_AT_08(text) (LAYOUT_PAD(text)[byte_08] * (((uint64_t)pow_08_top << shift_top) | (((uint64_t)pow_08_hi << shift_hi) | (uint64_t)pow_08_lo)))
#define LAYOUT_AT_09(text) (LAYOUT_PAD(text)[byte_09] * (((uint64_t)pow_09_top << shift_top) | (((uint64_t)pow_09_hi << shift_hi) | (uint64_t)pow_09_lo)))
#define LAYOUT_AT_10(text) (LAYOUT_PAD(text)[byte_10] * (((uint64_t)pow_10_top << shift_top) | (((uint64_t)pow_10_hi << shift_hi) | (uint64_t)pow_10_lo)))
#define LAYOUT_AT_11(text) (LAYOUT_PAD(text)[byte_11] * (((uint64_t)pow_11_top << shift_top) | (((uint64_t)pow_11_hi << shift_hi) | (uint64_t)pow_11_lo)))
#define LAYOUT_AT_12(text) (LAYOUT_PAD(text)[byte_12] * (((uint64_t)pow_12_hi << shift_hi) | (uint64_t)pow_12_lo))
#define LAYOUT_AT_13(text) (LAYOUT_PAD(text)[byte_13] * (((uint64_t)pow_13_top << shift_top) | (((uint64_t)pow_13_hi << shift_hi) | (uint64_t)pow_13_lo)))
#define LAYOUT_AT_14(text) (LAYOUT_PAD(text)[byte_14] * (((uint64_t)pow_14_hi << shift_hi) | (uint64_t)pow_14_lo))
#define LAYOUT_AT_15(text) (LAYOUT_PAD(text)[byte_15] * (((uint64_t)pow_15_hi << shift_hi) | (uint64_t)pow_15_lo))
#define LAYOUT_AT_16(text) (LAYOUT_PAD(text)[byte_16] * (((uint64_t)pow_16_top << shift_top) | (((uint64_t)pow_16_hi << shift_hi) | (uint64_t)pow_16_lo)))
#define LAYOUT_AT_17(text) (LAYOUT_PAD(text)[byte_17] * (((uint64_t)pow_17_top << shift_top) | (((uint64_t)pow_17_hi << shift_hi) | (uint64_t)pow_17_lo)))
#define LAYOUT_AT_18(text) (LAYOUT_PAD(text)[byte_18] * (((uint64_t)pow_18_top << shift_top) | (((uint64_t)pow_18_hi << shift_hi) | (uint64_t)pow_18_lo)))
#define LAYOUT_AT_19(text) (LAYOUT_PAD(text)[byte_19] * (((uint64_t)pow_19_top << shift_top) | (((uint64_t)pow_19_hi << shift_hi) | (uint64_t)pow_19_lo)))
#define LAYOUT_NAME_04(text) (LAYOUT_AT_00(text) + LAYOUT_AT_01(text) + LAYOUT_AT_02(text) + LAYOUT_AT_03(text))
#define LAYOUT_NAME_08(text) (LAYOUT_NAME_04(text) + LAYOUT_AT_04(text) + LAYOUT_AT_05(text) + LAYOUT_AT_06(text) + LAYOUT_AT_07(text))
#define LAYOUT_NAME_12(text) (LAYOUT_NAME_08(text) + LAYOUT_AT_08(text) + LAYOUT_AT_09(text) + LAYOUT_AT_10(text) + LAYOUT_AT_11(text))
#define LAYOUT_NAME_16(text) (LAYOUT_NAME_12(text) + LAYOUT_AT_12(text) + LAYOUT_AT_13(text) + LAYOUT_AT_14(text) + LAYOUT_AT_15(text))
#define LAYOUT_NAME_20(text) (LAYOUT_NAME_16(text) + LAYOUT_AT_16(text) + LAYOUT_AT_17(text) + LAYOUT_AT_18(text) + LAYOUT_AT_19(text))
#define LAYOUT_PLACE(offset, size) (((uint64_t)(offset) * prime + (size)) * prime + second)
#define LAYOUT_SIZE(member) (sizeof(((JuiSnapshotState *)0)->member))
#define LAYOUT_MEMBER(name, member) (name * LAYOUT_PLACE(offsetof(JuiSnapshotState, member), LAYOUT_SIZE(member)))
#define LAYOUT_ITEM(name, type) (name * LAYOUT_PLACE(0, sizeof(type)))
#define LAYOUT_TAG(name, tag) (name * (uint64_t)(tag))
#define LAYOUT_FIELD(tag, type, field, name) ((name * prime + (uint64_t)(tag)) * LAYOUT_PLACE(offsetof(type, field), sizeof(((type *)0)->field)))

const uint64_t jui_snapshot_layout_hash =
    LAYOUT_MEMBER(LAYOUT_NAME_12("layout_hash"), layout_hash) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("records"), records) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("sequence"), sequence) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("surface"), surface) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("focus"), focus) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("input_cause"), input_cause) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("answered"), answered) +
    LAYOUT_MEMBER(LAYOUT_NAME_16("outbox_sequence"), outbox_sequence) +
    LAYOUT_MEMBER(LAYOUT_NAME_16("windows_asked"), windows_asked) +
    LAYOUT_MEMBER(LAYOUT_NAME_04("rows"), rows) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("local_bytes"), local_bytes) +
    LAYOUT_MEMBER(LAYOUT_NAME_16("item_state_count"), item_state_count) +
    LAYOUT_MEMBER(LAYOUT_NAME_20("item_state_dropped"), item_state_dropped) +
    LAYOUT_MEMBER(LAYOUT_NAME_04("said"), said) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("say_next"), say_next) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("notice_flags"), notice_flags) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("told_bytes"), told_bytes) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("windows"), windows) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("scope_count"), scope_count) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("gutter_count"), gutter_count) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("gutters"), gutters) +
    LAYOUT_MEMBER(LAYOUT_NAME_04("drag"), drag) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("clock"), clock) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("packages"), packages) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("press"), press) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("acted"), acted) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("meant"), meant) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("history"), history) +
    LAYOUT_MEMBER(LAYOUT_NAME_08("theme"), theme) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("move_count"), move_count) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("open_count"), open_count) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("kept_lengths"), kept_lengths) +
    LAYOUT_MEMBER(LAYOUT_NAME_12("await_count"), await_count) +
    LAYOUT_ITEM(LAYOUT_NAME_08("state"), JuiSnapshotState) +
    LAYOUT_ITEM(LAYOUT_NAME_04("move"), JuiMotionKept) +
    LAYOUT_ITEM(LAYOUT_NAME_12("open overlay"), JuiOpenOverlay) +
    LAYOUT_ITEM(LAYOUT_NAME_12("press effect"), JuiPressEffect) +
    LAYOUT_ITEM(LAYOUT_NAME_08("scope"), JuiScope) +
    LAYOUT_ITEM(LAYOUT_NAME_12("item state"), JuiSnapshotItemState) +
    LAYOUT_ITEM(LAYOUT_NAME_12("item head"), JuiItemState) +
    LAYOUT_ITEM(LAYOUT_NAME_08("anchor"), JuiAnchor) +
    LAYOUT_ITEM(LAYOUT_NAME_04("row"), JuiSnapshotRow) +
    LAYOUT_ITEM(LAYOUT_NAME_08("change"), JuiChange) +
    LAYOUT_ITEM(LAYOUT_NAME_08("typed"), JuiTyped) +
    LAYOUT_ITEM(LAYOUT_NAME_12("local text"), SnapshotLocal) +
    LAYOUT_ITEM(LAYOUT_NAME_08("await"), JuiAwait) +
    LAYOUT_ITEM(LAYOUT_NAME_04("told"), JuiTold) +
    LAYOUT_ITEM(LAYOUT_NAME_20("kept word of an item"), uint32_t) +
    LAYOUT_ITEM(LAYOUT_NAME_12("route entry"), SnapshotRoute) +
    LAYOUT_ITEM(LAYOUT_NAME_12("route book"), SnapshotRoutes) +
    LAYOUT_ITEM(LAYOUT_NAME_12("route error"), JuiRouteError) +
    LAYOUT_TAG(LAYOUT_NAME_20("JuiSnapshotWindow"), tag_window) +
    LAYOUT_TAG(LAYOUT_NAME_20("JuiSnapshotHistory"), tag_history) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiSnapshotTheme"), tag_theme) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiSnapshotRow"), tag_row) +
    LAYOUT_TAG(LAYOUT_NAME_20("JuiSnapshotItemState"), tag_item_state) +
    LAYOUT_TAG(LAYOUT_NAME_12("JuiItemState"), tag_item_head) +
    LAYOUT_TAG(LAYOUT_NAME_12("JuiAnchor"), tag_anchor) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiPlace"), tag_place) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiShift"), tag_shift) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiPan"), tag_pan) +
    LAYOUT_TAG(LAYOUT_NAME_12("JuiGutter"), tag_gutter) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiFocus"), tag_focus) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiDrag"), tag_drag) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiPress"), tag_press) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiMeant"), tag_meant) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiScope"), tag_scope) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiOpenOverlay"), tag_open_overlay) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiPressEffect"), tag_press_effect) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiDraw"), tag_draw) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiMotionKept"), tag_motion_kept) +
    LAYOUT_TAG(LAYOUT_NAME_12("JuiChange"), tag_change) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiTypedField"), tag_typed_field) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiTyped"), tag_typed) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiAwait"), tag_await) +
    LAYOUT_TAG(LAYOUT_NAME_08("JuiTold"), tag_told) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiRouteError"), tag_route_error) +
    LAYOUT_TAG(LAYOUT_NAME_16("JuiRouteEntry"), tag_route_entry) +
    LAYOUT_TAG(LAYOUT_NAME_16("SnapshotLocal"), tag_local) +
    LAYOUT_TAG(LAYOUT_NAME_16("SnapshotRoute"), tag_route) +
    LAYOUT_TAG(LAYOUT_NAME_16("SnapshotRoutes"), tag_route_book) +
    LAYOUT_FIELD(tag_window, JuiSnapshotWindow, slot, LAYOUT_NAME_04("slot")) +
    LAYOUT_FIELD(tag_window, JuiSnapshotWindow, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_window, JuiSnapshotWindow, first, LAYOUT_NAME_08("first")) +
    LAYOUT_FIELD(tag_window, JuiSnapshotWindow, count, LAYOUT_NAME_08("count")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, count, LAYOUT_NAME_08("count")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, done, LAYOUT_NAME_04("done")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, used, LAYOUT_NAME_04("used")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, surface, LAYOUT_NAME_08("surface")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, caret, LAYOUT_NAME_08("caret")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, kind, LAYOUT_NAME_04("kind")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, hint, LAYOUT_NAME_04("hint")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, hint_caret, LAYOUT_NAME_12("hint_caret")) +
    LAYOUT_FIELD(tag_history, JuiSnapshotHistory, typed, LAYOUT_NAME_08("typed")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, theme, LAYOUT_NAME_08("theme")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, mode, LAYOUT_NAME_04("mode")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, density, LAYOUT_NAME_08("density")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, high_contrast, LAYOUT_NAME_16("high_contrast")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, reduced_motion, LAYOUT_NAME_16("reduced_motion")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, phone, LAYOUT_NAME_08("phone")) +
    LAYOUT_FIELD(tag_theme, JuiSnapshotTheme, text_scale_percent, LAYOUT_NAME_20("text_scale_percent")) +
    LAYOUT_FIELD(tag_row, JuiSnapshotRow, slot, LAYOUT_NAME_04("slot")) +
    LAYOUT_FIELD(tag_row, JuiSnapshotRow, state, LAYOUT_NAME_08("state")) +
    LAYOUT_FIELD(tag_item_state, JuiSnapshotItemState, slot, LAYOUT_NAME_04("slot")) +
    LAYOUT_FIELD(tag_item_state, JuiSnapshotItemState, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_item_state, JuiSnapshotItemState, value, LAYOUT_NAME_08("value")) +
    LAYOUT_FIELD(tag_item_state, JuiSnapshotItemState, anchor, LAYOUT_NAME_08("anchor")) +
    LAYOUT_FIELD(tag_item_head, JuiItemState, row, LAYOUT_NAME_04("row")) +
    LAYOUT_FIELD(tag_item_head, JuiItemState, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_item_head, JuiItemState, value, LAYOUT_NAME_08("value")) +
    LAYOUT_FIELD(tag_anchor, JuiAnchor, index, LAYOUT_NAME_08("index")) +
    LAYOUT_FIELD(tag_anchor, JuiAnchor, key, LAYOUT_NAME_04("key")) +
    LAYOUT_FIELD(tag_anchor, JuiAnchor, place, LAYOUT_NAME_08("place")) +
    LAYOUT_FIELD(tag_anchor, JuiAnchor, mean, LAYOUT_NAME_04("mean")) +
    LAYOUT_FIELD(tag_place, JuiPlace, row, LAYOUT_NAME_04("row")) +
    LAYOUT_FIELD(tag_place, JuiPlace, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_shift, JuiShift, across, LAYOUT_NAME_08("across")) +
    LAYOUT_FIELD(tag_shift, JuiShift, down, LAYOUT_NAME_04("down")) +
    LAYOUT_FIELD(tag_pan, JuiPan, armed, LAYOUT_NAME_08("armed")) +
    LAYOUT_FIELD(tag_pan, JuiPan, active, LAYOUT_NAME_08("active")) +
    LAYOUT_FIELD(tag_pan, JuiPan, start, LAYOUT_NAME_08("start")) +
    LAYOUT_FIELD(tag_pan, JuiPan, used, LAYOUT_NAME_04("used")) +
    LAYOUT_FIELD(tag_gutter, JuiGutter, row, LAYOUT_NAME_04("row")) +
    LAYOUT_FIELD(tag_gutter, JuiGutter, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_gutter, JuiGutter, box, LAYOUT_NAME_04("box")) +
    LAYOUT_FIELD(tag_gutter, JuiGutter, height, LAYOUT_NAME_08("height")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, row, LAYOUT_NAME_04("row")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, within_row, LAYOUT_NAME_12("within_row")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, within_item, LAYOUT_NAME_12("within_item")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, list, LAYOUT_NAME_04("list")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, index, LAYOUT_NAME_08("index")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, caret, LAYOUT_NAME_08("caret")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, anchor, LAYOUT_NAME_08("anchor")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, hover_row, LAYOUT_NAME_12("hover_row")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, hover_item, LAYOUT_NAME_12("hover_item")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, hover_at, LAYOUT_NAME_08("hover_at")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, keyboard, LAYOUT_NAME_08("keyboard")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, finger, LAYOUT_NAME_08("finger")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, muted, LAYOUT_NAME_08("muted")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, was_shown, LAYOUT_NAME_12("was_shown")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, slot, LAYOUT_NAME_04("slot")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, compose_start, LAYOUT_NAME_16("compose_start")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, compose_end, LAYOUT_NAME_12("compose_end")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, compose_over, LAYOUT_NAME_12("compose_over")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, cut_row, LAYOUT_NAME_08("cut_row")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, cut_item, LAYOUT_NAME_08("cut_item")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, cut_text, LAYOUT_NAME_08("cut_text")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, clicks, LAYOUT_NAME_08("clicks")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, click_time, LAYOUT_NAME_12("click_time")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, click_point, LAYOUT_NAME_12("click_point")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, click_row, LAYOUT_NAME_12("click_row")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, selecting, LAYOUT_NAME_12("selecting")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, select_all, LAYOUT_NAME_12("select_all")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, caret_reveal, LAYOUT_NAME_12("caret_reveal")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, by_tab, LAYOUT_NAME_08("by_tab")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, tab_pending, LAYOUT_NAME_12("tab_pending")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, caret_column, LAYOUT_NAME_12("caret_column")) +
    LAYOUT_FIELD(tag_focus, JuiFocus, order, LAYOUT_NAME_08("order")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, place, LAYOUT_NAME_08("place")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, axis, LAYOUT_NAME_04("axis")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, start, LAYOUT_NAME_08("start")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, start_offset, LAYOUT_NAME_12("start_offset")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, last, LAYOUT_NAME_04("last")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, last_raw, LAYOUT_NAME_08("last_raw")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, raw, LAYOUT_NAME_04("raw")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, fine, LAYOUT_NAME_04("fine")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, velocity, LAYOUT_NAME_08("velocity")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, motion_clock, LAYOUT_NAME_12("motion_clock")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, fling_duration, LAYOUT_NAME_16("fling_duration")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, fling_distance, LAYOUT_NAME_16("fling_distance")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, travelled, LAYOUT_NAME_12("travelled")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, forward, LAYOUT_NAME_08("forward")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, pressed, LAYOUT_NAME_08("pressed")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, dragging, LAYOUT_NAME_08("dragging")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, gliding, LAYOUT_NAME_08("gliding")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, extent, LAYOUT_NAME_08("extent")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, start_pull, LAYOUT_NAME_12("start_pull")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, over, LAYOUT_NAME_04("over")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, rest, LAYOUT_NAME_04("rest")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, speed, LAYOUT_NAME_08("speed")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, travel, LAYOUT_NAME_08("travel")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, carried_forward, LAYOUT_NAME_16("carried_forward")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, flicks, LAYOUT_NAME_08("flicks")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, gain, LAYOUT_NAME_04("gain")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, springing, LAYOUT_NAME_12("springing")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, held, LAYOUT_NAME_04("held")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, hovering, LAYOUT_NAME_08("hovering")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, spring_age, LAYOUT_NAME_12("spring_age")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, spring_place, LAYOUT_NAME_12("spring_place")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, spring_speed, LAYOUT_NAME_12("spring_speed")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, thumb, LAYOUT_NAME_08("thumb")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, undecided, LAYOUT_NAME_12("undecided")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_across, LAYOUT_NAME_12("bar_across")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, grab, LAYOUT_NAME_04("grab")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar, LAYOUT_NAME_04("bar")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_hold, LAYOUT_NAME_08("bar_hold")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_hold_at, LAYOUT_NAME_12("bar_hold_at")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_seen, LAYOUT_NAME_08("bar_seen")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, told, LAYOUT_NAME_04("told")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, moved, LAYOUT_NAME_08("moved")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, moved_at, LAYOUT_NAME_08("moved_at")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, shown_at, LAYOUT_NAME_08("shown_at")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, mouse, LAYOUT_NAME_08("mouse")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, mouse_known, LAYOUT_NAME_12("mouse_known")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, hover_again, LAYOUT_NAME_12("hover_again")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, hover_due, LAYOUT_NAME_12("hover_due")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, pan, LAYOUT_NAME_04("pan")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_was, LAYOUT_NAME_08("bar_was")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_wide_at, LAYOUT_NAME_12("bar_wide_at")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_wide_share, LAYOUT_NAME_16("bar_wide_share")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_was_across, LAYOUT_NAME_16("bar_was_across")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_wide, LAYOUT_NAME_08("bar_wide")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, bar_wide_moving, LAYOUT_NAME_16("bar_wide_moving")) +
    LAYOUT_FIELD(tag_drag, JuiDrag, follows, LAYOUT_NAME_08("follows")) +
    LAYOUT_FIELD(tag_press, JuiPress, down, LAYOUT_NAME_04("down")) +
    LAYOUT_FIELD(tag_press, JuiPress, place, LAYOUT_NAME_08("place")) +
    LAYOUT_FIELD(tag_press, JuiPress, point, LAYOUT_NAME_08("point")) +
    LAYOUT_FIELD(tag_press, JuiPress, origin, LAYOUT_NAME_08("origin")) +
    LAYOUT_FIELD(tag_press, JuiPress, part, LAYOUT_NAME_04("part")) +
    LAYOUT_FIELD(tag_press, JuiPress, armed, LAYOUT_NAME_08("armed")) +
    LAYOUT_FIELD(tag_press, JuiPress, finger, LAYOUT_NAME_08("finger")) +
    LAYOUT_FIELD(tag_press, JuiPress, active, LAYOUT_NAME_08("active")) +
    LAYOUT_FIELD(tag_press, JuiPress, captured, LAYOUT_NAME_08("captured")) +
    LAYOUT_FIELD(tag_press, JuiPress, unseen, LAYOUT_NAME_08("unseen")) +
    LAYOUT_FIELD(tag_press, JuiPress, held, LAYOUT_NAME_04("held")) +
    LAYOUT_FIELD(tag_press, JuiPress, drawn, LAYOUT_NAME_08("drawn")) +
    LAYOUT_FIELD(tag_press, JuiPress, turned, LAYOUT_NAME_08("turned")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, place, LAYOUT_NAME_08("place")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, told, LAYOUT_NAME_04("told")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, time, LAYOUT_NAME_04("time")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, told_at, LAYOUT_NAME_08("told_at")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, act, LAYOUT_NAME_04("act")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, parts, LAYOUT_NAME_08("parts")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, changed, LAYOUT_NAME_08("changed")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, unsent, LAYOUT_NAME_08("unsent")) +
    LAYOUT_FIELD(tag_meant, JuiMeant, unseen, LAYOUT_NAME_08("unseen")) +
    LAYOUT_FIELD(tag_scope, JuiScope, row, LAYOUT_NAME_04("row")) +
    LAYOUT_FIELD(tag_scope, JuiScope, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_scope, JuiScope, opener_row, LAYOUT_NAME_12("opener_row")) +
    LAYOUT_FIELD(tag_scope, JuiScope, opener_item, LAYOUT_NAME_12("opener_item")) +
    LAYOUT_FIELD(tag_scope, JuiScope, trap, LAYOUT_NAME_04("trap")) +
    LAYOUT_FIELD(tag_scope, JuiScope, list, LAYOUT_NAME_04("list")) +
    LAYOUT_FIELD(tag_scope, JuiScope, index, LAYOUT_NAME_08("index")) +
    LAYOUT_FIELD(tag_scope, JuiScope, caret, LAYOUT_NAME_08("caret")) +
    LAYOUT_FIELD(tag_scope, JuiScope, anchor, LAYOUT_NAME_08("anchor")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, component, LAYOUT_NAME_12("component")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, layer, LAYOUT_NAME_08("layer")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, sequence, LAYOUT_NAME_08("sequence")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, since, LAYOUT_NAME_08("since")) +
    LAYOUT_FIELD(tag_open_overlay, JuiOpenOverlay, rested, LAYOUT_NAME_08("rested")) +
    LAYOUT_FIELD(tag_press_effect, JuiPressEffect, place, LAYOUT_NAME_08("place")) +
    LAYOUT_FIELD(tag_press_effect, JuiPressEffect, point, LAYOUT_NAME_08("point")) +
    LAYOUT_FIELD(tag_press_effect, JuiPressEffect, down, LAYOUT_NAME_04("down")) +
    LAYOUT_FIELD(tag_press_effect, JuiPressEffect, lifted, LAYOUT_NAME_08("lifted")) +
    LAYOUT_FIELD(tag_press_effect, JuiPressEffect, flags, LAYOUT_NAME_08("flags")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, kind, LAYOUT_NAME_04("kind")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, point, LAYOUT_NAME_08("point")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, size, LAYOUT_NAME_04("size")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, style, LAYOUT_NAME_08("style")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, text_offset, LAYOUT_NAME_12("text_offset")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, text_length, LAYOUT_NAME_12("text_length")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, clip, LAYOUT_NAME_04("clip")) +
    LAYOUT_FIELD(tag_draw, JuiDraw, node, LAYOUT_NAME_04("node")) +
    LAYOUT_FIELD(tag_motion_kept, JuiMotionKept, index, LAYOUT_NAME_08("index")) +
    LAYOUT_FIELD(tag_motion_kept, JuiMotionKept, draw, LAYOUT_NAME_04("draw")) +
    LAYOUT_FIELD(tag_change, JuiChange, start, LAYOUT_NAME_08("start")) +
    LAYOUT_FIELD(tag_change, JuiChange, before, LAYOUT_NAME_08("before")) +
    LAYOUT_FIELD(tag_change, JuiChange, after, LAYOUT_NAME_08("after")) +
    LAYOUT_FIELD(tag_change, JuiChange, kind, LAYOUT_NAME_04("kind")) +
    LAYOUT_FIELD(tag_change, JuiChange, cause, LAYOUT_NAME_08("cause")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, time, LAYOUT_NAME_04("time")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, name, LAYOUT_NAME_04("name")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, surface, LAYOUT_NAME_08("surface")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, before, LAYOUT_NAME_08("before")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, newest, LAYOUT_NAME_08("newest")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, saved, LAYOUT_NAME_08("saved")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, length, LAYOUT_NAME_08("length")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, masked, LAYOUT_NAME_08("masked")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, path, LAYOUT_NAME_04("path")) +
    LAYOUT_FIELD(tag_typed_field, JuiTypedField, chosen, LAYOUT_NAME_08("chosen")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, over, LAYOUT_NAME_04("over")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, next, LAYOUT_NAME_04("next")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, opened, LAYOUT_NAME_08("opened")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, told, LAYOUT_NAME_04("told")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, stale, LAYOUT_NAME_08("stale")) +
    LAYOUT_FIELD(tag_typed, JuiTyped, fields, LAYOUT_NAME_08("fields")) +
    LAYOUT_FIELD(tag_await, JuiAwait, since, LAYOUT_NAME_08("since")) +
    LAYOUT_FIELD(tag_await, JuiAwait, component, LAYOUT_NAME_12("component")) +
    LAYOUT_FIELD(tag_await, JuiAwait, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_await, JuiAwait, length, LAYOUT_NAME_08("length")) +
    LAYOUT_FIELD(tag_await, JuiAwait, flags, LAYOUT_NAME_08("flags")) +
    LAYOUT_FIELD(tag_await, JuiAwait, path, LAYOUT_NAME_04("path")) +
    LAYOUT_FIELD(tag_told, JuiTold, cause, LAYOUT_NAME_08("cause")) +
    LAYOUT_FIELD(tag_told, JuiTold, surface, LAYOUT_NAME_08("surface")) +
    LAYOUT_FIELD(tag_told, JuiTold, count, LAYOUT_NAME_08("count")) +
    LAYOUT_FIELD(tag_told, JuiTold, length, LAYOUT_NAME_08("length")) +
    LAYOUT_FIELD(tag_told, JuiTold, text, LAYOUT_NAME_04("text")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, code, LAYOUT_NAME_04("code")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, surface, LAYOUT_NAME_08("surface")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, ident_length, LAYOUT_NAME_12("ident_length")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, message_length, LAYOUT_NAME_16("message_length")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, ident, LAYOUT_NAME_08("ident")) +
    LAYOUT_FIELD(tag_route_error, JuiRouteError, message, LAYOUT_NAME_08("message")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, key, LAYOUT_NAME_04("key")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, surface, LAYOUT_NAME_08("surface")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, scope, LAYOUT_NAME_08("scope")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, state, LAYOUT_NAME_08("state")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, serial, LAYOUT_NAME_08("serial")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, age, LAYOUT_NAME_04("age")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, activated, LAYOUT_NAME_12("activated")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, program_length, LAYOUT_NAME_16("program_length")) +
    LAYOUT_FIELD(tag_route_entry, JuiRouteEntry, value_length, LAYOUT_NAME_12("value_length")) +
    LAYOUT_FIELD(tag_local, SnapshotLocal, slot, LAYOUT_NAME_04("slot")) +
    LAYOUT_FIELD(tag_local, SnapshotLocal, item, LAYOUT_NAME_04("item")) +
    LAYOUT_FIELD(tag_local, SnapshotLocal, length, LAYOUT_NAME_08("length")) +
    LAYOUT_FIELD(tag_route, SnapshotRoute, index, LAYOUT_NAME_08("index")) +
    LAYOUT_FIELD(tag_route, SnapshotRoute, entry, LAYOUT_NAME_08("entry")) +
    LAYOUT_FIELD(tag_route_book, SnapshotRoutes, entries, LAYOUT_NAME_08("entries")) +
    LAYOUT_FIELD(tag_route_book, SnapshotRoutes, error_used, LAYOUT_NAME_12("error_used")) +
    LAYOUT_FIELD(tag_route_book, SnapshotRoutes, serial_next, LAYOUT_NAME_12("serial_next")) +
    LAYOUT_FIELD(tag_route_book, SnapshotRoutes, scope_next, LAYOUT_NAME_12("scope_next")) +
    LAYOUT_FIELD(tag_route_book, SnapshotRoutes, clock_now, LAYOUT_NAME_12("clock_now")) +
    LAYOUT_NAME_20("values in one entry");

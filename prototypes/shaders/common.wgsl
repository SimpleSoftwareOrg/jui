// common.wgsl: capacities, design tokens, buffer structs and integer geometry shared by every pass.

const MAX_NODES: u32 = 4096u;
const PRIMS_PER_NODE: u32 = 4u;
const MAX_PRIMS: u32 = 16384u;
const MAX_DEPTH: u32 = 16u;
const MAX_GRID_TRACKS: u32 = 32u;
const MAX_TRACK_LISTS: u32 = 256u;
const MAX_FIXED_TRACK_UNITS: u32 = 1024u;
const MAX_FR_WEIGHT: u32 = 255u;
const MAX_VIEWPORT_WIDTH: u32 = 2048u;
const MAX_VIEWPORT_HEIGHT: u32 = 1280u;
const TILE_SIZE_PX: u32 = 16u;
const MAX_TILE_COLUMNS: u32 = 128u;
const MAX_TILE_ROWS: u32 = 80u;
const MAX_TILES: u32 = 10240u;
const TILE_LIST_CAP: u32 = 48u;
const MAX_TILE_ENTRIES: u32 = 491520u;
const MAX_TEXT_BYTES: u32 = 65536u;
const MAX_TEXT_WORDS: u32 = 16384u;
const MAX_INPUT_EVENTS: u32 = 256u;
const WORKGROUP_SIZE: u32 = 64u;

const NO_NODE: u32 = 0xffffffffu;
const NO_PRIM: u32 = 0xffffffffu;
const NO_TRACK_LIST: u32 = 0xffffffffu;
const TRACK_FR_FLAG: u32 = 0x80000000u;
const TRACK_AMOUNT_MASK: u32 = 0x7fffffffu;
const ROOT_NODE: u32 = 0u;

const KIND_SURFACE: u32 = 0u;
const KIND_LABEL: u32 = 1u;
const KIND_BUTTON: u32 = 2u;
const KIND_TOGGLE: u32 = 3u;
const KIND_CHECKBOX: u32 = 4u;
const KIND_SLIDER: u32 = 5u;
const KIND_PROGRESS: u32 = 6u;
const KIND_TEXT_FIELD: u32 = 7u;
const KIND_LIST_ROW: u32 = 8u;
const KIND_DIVIDER: u32 = 9u;
const KIND_BADGE: u32 = 10u;
const KIND_ICON: u32 = 11u;
const KIND_COUNT: u32 = 12u;

const STATE_HOVER: u32 = 1u;
const STATE_PRESSED: u32 = 2u;
const STATE_FOCUSED: u32 = 4u;
const STATE_DISABLED: u32 = 8u;
const STATE_CHECKED: u32 = 16u;
const STATE_SELECTED: u32 = 32u;

const NODE_VALID: u32 = 0u;
const NODE_BAD_ORDER: u32 = 1u;
const NODE_TOO_DEEP: u32 = 2u;
const NODE_BAD_SLOT: u32 = 4u;
const NODE_BAD_GRID: u32 = 8u;
const NODE_BAD_KIND: u32 = 16u;
const NODE_BAD_TEXT: u32 = 32u;
const NODE_INVALID_ANCESTOR: u32 = 64u;

const PRIM_NONE: u32 = 0u;
const PRIM_BOX: u32 = 1u;
const PRIM_BORDER: u32 = 2u;
const PRIM_TEXT: u32 = 3u;
const PRIM_ICON: u32 = 4u;

const ICON_CHECK: u32 = 0u;
const ICON_CHEVRON: u32 = 1u;
const ICON_CROSS: u32 = 2u;
const ICON_PLUS: u32 = 3u;
const ICON_DOT: u32 = 4u;
const ICON_COUNT: u32 = 5u;

const ALIGN_START: u32 = 0u;
const ALIGN_CENTRE: u32 = 1u;

const CHECK_INVALID: u32 = 1u;
const CHECK_OUTSIDE_PARENT: u32 = 2u;
const CHECK_TEXT_OVERFLOW: u32 = 4u;
const CHECK_TAP_TARGET: u32 = 8u;
const CHECK_SIBLING_OVERLAP: u32 = 16u;
const CHECK_TOKEN: u32 = 32u;
const CHECK_CONTRAST: u32 = 64u;
const CHECK_EMPTY: u32 = 128u;
const CHECK_KIND_COUNT: u32 = 8u;
const CHECK_COUNTS_LEN: u32 = 9u;

const INPUT_NONE: u32 = 0u;
const INPUT_POINTER_DOWN: u32 = 1u;
const INPUT_POINTER_MOVE: u32 = 2u;
const INPUT_POINTER_UP: u32 = 3u;
const INPUT_KEY: u32 = 4u;

const UI_NONE: u32 = 0u;
const UI_HOVER: u32 = 1u;
const UI_PRESS: u32 = 2u;
const UI_ACTIVATE: u32 = 3u;
const UI_DRAG_VALUE: u32 = 4u;
const UI_FOCUS: u32 = 5u;
const UI_KEY: u32 = 6u;
const UI_CANCEL: u32 = 7u;

const SPACING_COUNT: u32 = 8u;
const SPACING_PX = array<i32, 8>(0, 2, 4, 8, 12, 16, 24, 32);
const TRACK_UNIT_PX: i32 = 4;

const RADIUS_COUNT: u32 = 5u;
const RADIUS_PILL: u32 = 4u;
const RADIUS_PX = array<i32, 5>(0, 4, 8, 12, 0);

const TEXT_SIZE_COUNT: u32 = 3u;
const TEXT_SCALE = array<i32, 3>(1, 2, 3);
const FONT_ADVANCE_PX: i32 = 9;
const FONT_LINE_PX: i32 = 18;
const FIRST_PRINTABLE_CHAR: u32 = 32u;
const LAST_PRINTABLE_CHAR: u32 = 126u;
const REPLACEMENT_CHAR: u32 = 63u;

const VALUE_MAX: u32 = 1000u;
const MIN_TAP_TARGET_PX: i32 = 44;
const CONTRAST_MIN_X100: u32 = 450u;

const TEXT_INSET_PX: i32 = 8;
const BORDER_PX: u32 = 1u;
const FOCUS_RING_PX: u32 = 2u;
const DIVIDER_PX: i32 = 1;
const CARET_WIDTH_PX: i32 = 2;
const TOGGLE_TRACK_WIDTH_PX: i32 = 40;
const TOGGLE_TRACK_HEIGHT_PX: i32 = 24;
const TOGGLE_KNOB_INSET_PX: i32 = 3;
const CHECKBOX_SIZE_PX: i32 = 20;
const CONTROL_LABEL_GAP_PX: i32 = 8;
const SLIDER_TRACK_HEIGHT_PX: i32 = 6;
const SLIDER_KNOB_RADIUS_PX: i32 = 10;
const PROGRESS_HEIGHT_PX: i32 = 8;
const ICON_SIZE_PX: i32 = 16;
const ICON_STROKE_PX: u32 = 2u;
const HATCH_PERIOD_PX: u32 = 4u;

const COLOUR_NONE: u32 = 255u;
const PALETTE_SIZE: u32 = 20u;
const COLOUR_PAGE: u32 = 0u;
const COLOUR_SURFACE: u32 = 1u;
const COLOUR_SURFACE_ALT: u32 = 2u;
const COLOUR_BORDER: u32 = 3u;
const COLOUR_TEXT: u32 = 4u;
const COLOUR_TEXT_MUTED: u32 = 5u;
const COLOUR_PRIMARY: u32 = 6u;
const COLOUR_PRIMARY_HOVER: u32 = 7u;
const COLOUR_PRIMARY_PRESSED: u32 = 8u;
const COLOUR_ON_PRIMARY: u32 = 9u;
const COLOUR_SECONDARY: u32 = 10u;
const COLOUR_SECONDARY_HOVER: u32 = 11u;
const COLOUR_SECONDARY_PRESSED: u32 = 12u;
const COLOUR_SUCCESS: u32 = 13u;
const COLOUR_DANGER: u32 = 14u;
const COLOUR_DISABLED_FILL: u32 = 15u;
const COLOUR_DISABLED_TEXT: u32 = 16u;
const COLOUR_FOCUS_RING: u32 = 17u;
const COLOUR_HEADER: u32 = 18u;
const COLOUR_FAINT: u32 = 19u;
const COLOUR_DIAGNOSTIC_RGB: u32 = 0xff00ffu;

const PALETTE_RGB = array<u32, 20>(
    0xf1f5f9u, 0xffffffu, 0xe2e8f0u, 0xcbd5e1u, 0x0f172au,
    0x475569u, 0x1d4ed8u, 0x1e40afu, 0x1e3a8au, 0xffffffu,
    0xdbeafeu, 0xbfdbfeu, 0x93c5fdu, 0x15803du, 0xb91c1cu,
    0xe2e8f0u, 0x94a3b8u, 0xf59e0bu, 0x0f172au, 0xa8b3c2u
);

const HOVER_VARIANT = array<u32, 20>(
    0u, 2u, 3u, 3u, 4u, 5u, 7u, 8u, 8u, 9u,
    11u, 12u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u
);

const PRESSED_VARIANT = array<u32, 20>(
    0u, 3u, 3u, 3u, 4u, 5u, 8u, 8u, 8u, 9u,
    12u, 12u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u
);

// contrast-table: generated by tools/gen_contrast.py from PALETTE_RGB; entry [text * PALETTE_SIZE + background] = WCAG ratio x 100
const CONTRAST_X100 = array<u32, 400>(
    100u, 109u, 112u, 135u, 1629u, 691u, 611u, 796u, 945u, 109u, 111u, 129u, 164u, 457u, 590u, 112u, 234u, 196u, 1629u, 193u,
    109u, 100u, 123u, 148u, 1785u, 757u, 670u, 872u, 1035u, 100u, 122u, 142u, 180u, 501u, 647u, 123u, 256u, 214u, 1785u, 212u,
    112u, 123u, 100u, 120u, 1448u, 614u, 543u, 707u, 840u, 123u, 101u, 115u, 146u, 406u, 524u, 100u, 207u, 174u, 1448u, 172u,
    135u, 148u, 120u, 100u, 1202u, 510u, 451u, 587u, 697u, 148u, 121u, 104u, 121u, 337u, 435u, 120u, 172u, 144u, 1202u, 142u,
    1629u, 1785u, 1448u, 1202u, 100u, 235u, 266u, 204u, 172u, 1785u, 1463u, 1256u, 990u, 355u, 275u, 1448u, 696u, 831u, 100u, 840u,
    691u, 757u, 614u, 510u, 235u, 100u, 113u, 115u, 136u, 757u, 621u, 533u, 420u, 151u, 117u, 614u, 295u, 352u, 235u, 356u,
    611u, 670u, 543u, 451u, 266u, 113u, 100u, 130u, 154u, 670u, 549u, 471u, 371u, 133u, 103u, 543u, 261u, 312u, 266u, 315u,
    796u, 872u, 707u, 587u, 204u, 115u, 130u, 100u, 118u, 872u, 714u, 613u, 483u, 173u, 134u, 707u, 340u, 406u, 204u, 410u,
    945u, 1035u, 840u, 697u, 172u, 136u, 154u, 118u, 100u, 1035u, 848u, 728u, 574u, 206u, 160u, 840u, 403u, 482u, 172u, 487u,
    109u, 100u, 123u, 148u, 1785u, 757u, 670u, 872u, 1035u, 100u, 122u, 142u, 180u, 501u, 647u, 123u, 256u, 214u, 1785u, 212u,
    111u, 122u, 101u, 121u, 1463u, 621u, 549u, 714u, 848u, 122u, 100u, 116u, 147u, 411u, 530u, 101u, 210u, 176u, 1463u, 174u,
    129u, 142u, 115u, 104u, 1256u, 533u, 471u, 613u, 728u, 142u, 116u, 100u, 126u, 352u, 455u, 115u, 180u, 151u, 1256u, 149u,
    164u, 180u, 146u, 121u, 990u, 420u, 371u, 483u, 574u, 180u, 147u, 126u, 100u, 278u, 358u, 146u, 142u, 119u, 990u, 117u,
    457u, 501u, 406u, 337u, 355u, 151u, 133u, 173u, 206u, 501u, 411u, 352u, 278u, 100u, 128u, 406u, 195u, 233u, 355u, 236u,
    590u, 647u, 524u, 435u, 275u, 117u, 103u, 134u, 160u, 647u, 530u, 455u, 358u, 128u, 100u, 524u, 252u, 301u, 275u, 304u,
    112u, 123u, 100u, 120u, 1448u, 614u, 543u, 707u, 840u, 123u, 101u, 115u, 146u, 406u, 524u, 100u, 207u, 174u, 1448u, 172u,
    234u, 256u, 207u, 172u, 696u, 295u, 261u, 340u, 403u, 256u, 210u, 180u, 142u, 195u, 252u, 207u, 100u, 119u, 696u, 120u,
    196u, 214u, 174u, 144u, 831u, 352u, 312u, 406u, 482u, 214u, 176u, 151u, 119u, 233u, 301u, 174u, 119u, 100u, 831u, 101u,
    1629u, 1785u, 1448u, 1202u, 100u, 235u, 266u, 204u, 172u, 1785u, 1463u, 1256u, 990u, 355u, 275u, 1448u, 696u, 831u, 100u, 840u,
    193u, 212u, 172u, 142u, 840u, 356u, 315u, 410u, 487u, 212u, 174u, 149u, 117u, 236u, 304u, 172u, 120u, 101u, 840u, 100u
);
// end-contrast-table

struct Frame {
    viewport_width: u32,
    viewport_height: u32,
    node_count: u32,
    text_bytes: u32,
    input_count: u32,
    reserved_a: u32,
    reserved_b: u32,
    reserved_c: u32,
}

struct Node {
    parent: u32,
    kind: u32,
    state: u32,
    value: u32,
    column: u32,
    row: u32,
    column_span: u32,
    row_span: u32,
    grid_columns: u32,
    grid_rows: u32,
    gap: u32,
    padding: u32,
    column_tracks: u32,
    row_tracks: u32,
    text_start: u32,
    text_length: u32,
    fill_colour: u32,
    border_colour: u32,
    text_colour: u32,
    text_size: u32,
    radius: u32,
}

struct TrackList {
    tracks: array<u32, MAX_GRID_TRACKS>,
}

struct Prim {
    bounds: vec4<i32>,
    clip: vec4<i32>,
    kind: u32,
    colour: u32,
    radius: u32,
    stroke: u32,
    text_start: u32,
    text_length: u32,
    text_scale: u32,
    icon: u32,
}

struct BinSummary {
    overflowed_tiles: u32,
    longest_list: u32,
    total_entries: u32,
    tile_count: u32,
}

struct InputEvent {
    kind: u32,
    x: i32,
    y: i32,
    key: u32,
}

struct UiEvent {
    kind: u32,
    node: u32,
    value: u32,
    input_index: u32,
}

struct HitState {
    captured: u32,
    hovered: u32,
    focused: u32,
    processed: u32,
}

fn viewport_width(frame: Frame) -> u32 {
    return min(frame.viewport_width, MAX_VIEWPORT_WIDTH);
}

fn viewport_height(frame: Frame) -> u32 {
    return min(frame.viewport_height, MAX_VIEWPORT_HEIGHT);
}

fn live_node_count(frame: Frame) -> u32 {
    return min(frame.node_count, MAX_NODES);
}

fn live_input_count(frame: Frame) -> u32 {
    return min(frame.input_count, MAX_INPUT_EVENTS);
}

fn tile_columns(frame: Frame) -> u32 {
    return (viewport_width(frame) + TILE_SIZE_PX - 1u) / TILE_SIZE_PX;
}

fn tile_rows(frame: Frame) -> u32 {
    return (viewport_height(frame) + TILE_SIZE_PX - 1u) / TILE_SIZE_PX;
}

fn viewport_rect(frame: Frame) -> vec4<i32> {
    return vec4<i32>(0, 0, i32(viewport_width(frame)), i32(viewport_height(frame)));
}

fn empty_rect() -> vec4<i32> {
    return vec4<i32>(0, 0, 0, 0);
}

fn rect_width(rect: vec4<i32>) -> i32 {
    return rect.z - rect.x;
}

fn rect_height(rect: vec4<i32>) -> i32 {
    return rect.w - rect.y;
}

fn rect_is_empty(rect: vec4<i32>) -> bool {
    return rect.z <= rect.x || rect.w <= rect.y;
}

fn intersect_rects(first: vec4<i32>, second: vec4<i32>) -> vec4<i32> {
    let joined = vec4<i32>(max(first.xy, second.xy), min(first.zw, second.zw));
    if rect_is_empty(joined) {
        return empty_rect();
    }
    return joined;
}

fn rects_overlap(first: vec4<i32>, second: vec4<i32>) -> bool {
    return !rect_is_empty(intersect_rects(first, second));
}

fn rect_contains_rect(outer: vec4<i32>, inner: vec4<i32>) -> bool {
    return inner.x >= outer.x && inner.y >= outer.y && inner.z <= outer.z && inner.w <= outer.w;
}

fn rect_contains_point(rect: vec4<i32>, x: i32, y: i32) -> bool {
    return x >= rect.x && x < rect.z && y >= rect.y && y < rect.w;
}

fn inset_rect(rect: vec4<i32>, horizontal: i32, vertical: i32) -> vec4<i32> {
    let inset = vec4<i32>(rect.x + horizontal, rect.y + vertical, rect.z - horizontal, rect.w - vertical);
    return vec4<i32>(inset.xy, max(inset.zw, inset.xy));
}

fn centred_box(rect: vec4<i32>, width: i32, height: i32) -> vec4<i32> {
    let x = rect.x + (rect_width(rect) - width) / 2;
    let y = rect.y + (rect_height(rect) - height) / 2;
    return vec4<i32>(x, y, x + width, y + height);
}

fn is_interactive_kind(kind: u32) -> bool {
    return kind == KIND_BUTTON || kind == KIND_TOGGLE || kind == KIND_CHECKBOX || kind == KIND_SLIDER
        || kind == KIND_TEXT_FIELD || kind == KIND_LIST_ROW;
}

fn has_state(node: Node, flag: u32) -> bool {
    return (node.state & flag) != 0u;
}

fn is_palette_colour(colour: u32) -> bool {
    return colour < PALETTE_SIZE;
}

fn spacing_px(token: u32) -> i32 {
    return SPACING_PX[min(token, SPACING_COUNT - 1u)];
}

fn text_scale(node: Node) -> i32 {
    return TEXT_SCALE[min(node.text_size, TEXT_SIZE_COUNT - 1u)];
}

fn text_run_width(node: Node) -> i32 {
    return i32(node.text_length) * FONT_ADVANCE_PX * text_scale(node);
}

fn text_run_height(node: Node) -> i32 {
    return FONT_LINE_PX * text_scale(node);
}

fn radius_px(token: u32, rect: vec4<i32>) -> u32 {
    let half_side = min(rect_width(rect), rect_height(rect)) / 2;
    if token == RADIUS_PILL {
        return u32(max(half_side, 0));
    }
    return u32(clamp(RADIUS_PX[min(token, RADIUS_COUNT - 1u)], 0, max(half_side, 0)));
}

fn state_fill_colour(node: Node) -> u32 {
    if !is_palette_colour(node.fill_colour) {
        return node.fill_colour;
    }
    if has_state(node, STATE_DISABLED) {
        return COLOUR_DISABLED_FILL;
    }
    if has_state(node, STATE_PRESSED) {
        return PRESSED_VARIANT[node.fill_colour];
    }
    if has_state(node, STATE_HOVER) || has_state(node, STATE_SELECTED) {
        return HOVER_VARIANT[node.fill_colour];
    }
    return node.fill_colour;
}

fn state_text_colour(node: Node) -> u32 {
    if has_state(node, STATE_DISABLED) {
        return COLOUR_DISABLED_TEXT;
    }
    return node.text_colour;
}

fn control_area_width(kind: u32) -> i32 {
    if kind == KIND_TOGGLE {
        return TOGGLE_TRACK_WIDTH_PX + CONTROL_LABEL_GAP_PX;
    }
    if kind == KIND_CHECKBOX {
        return CHECKBOX_SIZE_PX + CONTROL_LABEL_GAP_PX;
    }
    return 0;
}

fn text_area(kind: u32, rect: vec4<i32>) -> vec4<i32> {
    let padded = inset_rect(rect, TEXT_INSET_PX, 0);
    if kind == KIND_TOGGLE || kind == KIND_CHECKBOX {
        let start = min(padded.x + control_area_width(kind), padded.z);
        return vec4<i32>(start, padded.y, padded.z, padded.w);
    }
    if kind == KIND_LIST_ROW {
        let end = max(padded.z - ICON_SIZE_PX - TEXT_INSET_PX, padded.x);
        return vec4<i32>(padded.x, padded.y, end, padded.w);
    }
    return padded;
}

fn text_alignment(kind: u32) -> u32 {
    if kind == KIND_BUTTON || kind == KIND_BADGE {
        return ALIGN_CENTRE;
    }
    return ALIGN_START;
}

fn text_run_bounds(node: Node, area: vec4<i32>) -> vec4<i32> {
    let width = text_run_width(node);
    let height = text_run_height(node);
    let y = area.y + (rect_height(area) - height) / 2;
    var x = area.x;
    if text_alignment(node.kind) == ALIGN_CENTRE {
        x = area.x + (rect_width(area) - width) / 2;
    }
    return vec4<i32>(x, y, x + width, y + height);
}

fn text_fits(node: Node, rect: vec4<i32>) -> bool {
    let area = text_area(node.kind, rect);
    return text_run_width(node) <= rect_width(area) && text_run_height(node) <= rect_height(area);
}

fn slider_track(rect: vec4<i32>) -> vec4<i32> {
    let track = inset_rect(rect, SLIDER_KNOB_RADIUS_PX, 0);
    let y = track.y + (rect_height(track) - SLIDER_TRACK_HEIGHT_PX) / 2;
    return vec4<i32>(track.x, y, track.z, y + SLIDER_TRACK_HEIGHT_PX);
}

fn slider_value_at(rect: vec4<i32>, x: i32) -> u32 {
    let track = slider_track(rect);
    let width = rect_width(track);
    if width <= 0 {
        return 0u;
    }
    let offset = clamp(x - track.x, 0, width);
    return u32(offset * i32(VALUE_MAX) / width);
}

fn slider_fill_width(rect: vec4<i32>, value: u32) -> i32 {
    let track = slider_track(rect);
    return rect_width(track) * i32(min(value, VALUE_MAX)) / i32(VALUE_MAX);
}

fn caret_index_at(node: Node, rect: vec4<i32>, x: i32) -> u32 {
    let run = text_run_bounds(node, text_area(node.kind, rect));
    let advance = FONT_ADVANCE_PX * text_scale(node);
    let index = (x - run.x + advance / 2) / advance;
    return u32(clamp(index, 0, i32(node.text_length)));
}

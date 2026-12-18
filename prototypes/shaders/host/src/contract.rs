use bytemuck::{Pod, Zeroable};
use std::collections::HashMap;

pub const MAX_NODES: u32 = 4096;
pub const PRIMS_PER_NODE: u32 = 4;
pub const MAX_PRIMS: u32 = 16384;
pub const MAX_DEPTH: u32 = 16;
pub const MAX_GRID_TRACKS: u32 = 32;
pub const MAX_TRACK_LISTS: u32 = 256;
pub const MAX_FIXED_TRACK_UNITS: u32 = 1024;
pub const MAX_FR_WEIGHT: u32 = 255;
pub const MAX_VIEWPORT_WIDTH: u32 = 2048;
pub const MAX_VIEWPORT_HEIGHT: u32 = 1280;
pub const TILE_SIZE_PX: u32 = 16;
pub const MAX_TILE_COLUMNS: u32 = 128;
pub const MAX_TILE_ROWS: u32 = 80;
pub const MAX_TILES: u32 = 10240;
pub const TILE_LIST_CAP: u32 = 48;
pub const MAX_TILE_ENTRIES: u32 = 491520;
pub const MAX_TEXT_BYTES: u32 = 65536;
pub const MAX_TEXT_WORDS: u32 = 16384;
pub const MAX_INPUT_EVENTS: u32 = 256;
pub const WORKGROUP_SIZE: u32 = 64;

pub const NO_NODE: u32 = 0xffff_ffff;
pub const NO_PRIM: u32 = 0xffff_ffff;
pub const NO_TRACK_LIST: u32 = 0xffff_ffff;
pub const TRACK_FR_FLAG: u32 = 0x8000_0000;
pub const TRACK_AMOUNT_MASK: u32 = 0x7fff_ffff;
pub const ROOT_NODE: u32 = 0;

pub const KIND_SURFACE: u32 = 0;
pub const KIND_LABEL: u32 = 1;
pub const KIND_BUTTON: u32 = 2;
pub const KIND_TOGGLE: u32 = 3;
pub const KIND_CHECKBOX: u32 = 4;
pub const KIND_SLIDER: u32 = 5;
pub const KIND_PROGRESS: u32 = 6;
pub const KIND_TEXT_FIELD: u32 = 7;
pub const KIND_LIST_ROW: u32 = 8;
pub const KIND_DIVIDER: u32 = 9;
pub const KIND_BADGE: u32 = 10;
pub const KIND_ICON: u32 = 11;
pub const KIND_COUNT: u32 = 12;

pub const STATE_HOVER: u32 = 1;
pub const STATE_PRESSED: u32 = 2;
pub const STATE_FOCUSED: u32 = 4;
pub const STATE_DISABLED: u32 = 8;
pub const STATE_CHECKED: u32 = 16;
pub const STATE_SELECTED: u32 = 32;

pub const NODE_VALID: u32 = 0;
pub const NODE_BAD_ORDER: u32 = 1;
pub const NODE_TOO_DEEP: u32 = 2;
pub const NODE_BAD_SLOT: u32 = 4;
pub const NODE_BAD_GRID: u32 = 8;
pub const NODE_BAD_KIND: u32 = 16;
pub const NODE_BAD_TEXT: u32 = 32;
pub const NODE_INVALID_ANCESTOR: u32 = 64;

pub const PRIM_NONE: u32 = 0;
pub const PRIM_BOX: u32 = 1;
pub const PRIM_BORDER: u32 = 2;
pub const PRIM_TEXT: u32 = 3;
pub const PRIM_ICON: u32 = 4;

pub const ICON_CHECK: u32 = 0;
pub const ICON_CHEVRON: u32 = 1;
pub const ICON_CROSS: u32 = 2;
pub const ICON_PLUS: u32 = 3;
pub const ICON_DOT: u32 = 4;
pub const ICON_COUNT: u32 = 5;

pub const ALIGN_START: u32 = 0;
pub const ALIGN_CENTRE: u32 = 1;

pub const CHECK_INVALID: u32 = 1;
pub const CHECK_OUTSIDE_PARENT: u32 = 2;
pub const CHECK_TEXT_OVERFLOW: u32 = 4;
pub const CHECK_TAP_TARGET: u32 = 8;
pub const CHECK_SIBLING_OVERLAP: u32 = 16;
pub const CHECK_TOKEN: u32 = 32;
pub const CHECK_CONTRAST: u32 = 64;
pub const CHECK_EMPTY: u32 = 128;
pub const CHECK_KIND_COUNT: u32 = 8;
pub const CHECK_COUNTS_LEN: u32 = 9;
pub const CHECK_NAMES: [&str; 8] =
    ["invalid", "outside-parent", "text-overflow", "tap-target", "sibling-overlap", "token", "contrast", "empty"];

pub const INPUT_NONE: u32 = 0;
pub const INPUT_POINTER_DOWN: u32 = 1;
pub const INPUT_POINTER_MOVE: u32 = 2;
pub const INPUT_POINTER_UP: u32 = 3;
pub const INPUT_KEY: u32 = 4;

pub const UI_NONE: u32 = 0;
pub const UI_HOVER: u32 = 1;
pub const UI_PRESS: u32 = 2;
pub const UI_ACTIVATE: u32 = 3;
pub const UI_DRAG_VALUE: u32 = 4;
pub const UI_FOCUS: u32 = 5;
pub const UI_KEY: u32 = 6;
pub const UI_CANCEL: u32 = 7;

pub const SPACING_COUNT: u32 = 8;
pub const SPACING_PX: [i32; 8] = [0, 2, 4, 8, 12, 16, 24, 32];
pub const TRACK_UNIT_PX: i32 = 4;
pub const RADIUS_COUNT: u32 = 5;
pub const RADIUS_PILL: u32 = 4;
pub const RADIUS_PX: [i32; 5] = [0, 4, 8, 12, 0];
pub const TEXT_SIZE_COUNT: u32 = 3;
pub const TEXT_SCALE: [i32; 3] = [1, 2, 3];
pub const FONT_ADVANCE_PX: i32 = 9;
pub const FONT_LINE_PX: i32 = 18;
pub const FIRST_PRINTABLE_CHAR: u32 = 32;
pub const LAST_PRINTABLE_CHAR: u32 = 126;
pub const REPLACEMENT_CHAR: u32 = 63;
pub const VALUE_MAX: u32 = 1000;
pub const MIN_TAP_TARGET_PX: i32 = 44;
pub const CONTRAST_MIN_X100: u32 = 450;
pub const TEXT_INSET_PX: i32 = 8;
pub const BORDER_PX: u32 = 1;
pub const FOCUS_RING_PX: u32 = 2;
pub const DIVIDER_PX: i32 = 1;
pub const CARET_WIDTH_PX: i32 = 2;
pub const TOGGLE_TRACK_WIDTH_PX: i32 = 40;
pub const TOGGLE_TRACK_HEIGHT_PX: i32 = 24;
pub const TOGGLE_KNOB_INSET_PX: i32 = 3;
pub const CHECKBOX_SIZE_PX: i32 = 20;
pub const CONTROL_LABEL_GAP_PX: i32 = 8;
pub const SLIDER_TRACK_HEIGHT_PX: i32 = 6;
pub const SLIDER_KNOB_RADIUS_PX: i32 = 10;
pub const PROGRESS_HEIGHT_PX: i32 = 8;
pub const ICON_SIZE_PX: i32 = 16;
pub const ICON_STROKE_PX: u32 = 2;
pub const HATCH_PERIOD_PX: u32 = 4;

pub const COLOUR_NONE: u32 = 255;
pub const PALETTE_SIZE: u32 = 20;
pub const COLOUR_PAGE: u32 = 0;
pub const COLOUR_SURFACE: u32 = 1;
pub const COLOUR_SURFACE_ALT: u32 = 2;
pub const COLOUR_BORDER: u32 = 3;
pub const COLOUR_TEXT: u32 = 4;
pub const COLOUR_TEXT_MUTED: u32 = 5;
pub const COLOUR_PRIMARY: u32 = 6;
pub const COLOUR_PRIMARY_HOVER: u32 = 7;
pub const COLOUR_PRIMARY_PRESSED: u32 = 8;
pub const COLOUR_ON_PRIMARY: u32 = 9;
pub const COLOUR_SECONDARY: u32 = 10;
pub const COLOUR_SECONDARY_HOVER: u32 = 11;
pub const COLOUR_SECONDARY_PRESSED: u32 = 12;
pub const COLOUR_SUCCESS: u32 = 13;
pub const COLOUR_DANGER: u32 = 14;
pub const COLOUR_DISABLED_FILL: u32 = 15;
pub const COLOUR_DISABLED_TEXT: u32 = 16;
pub const COLOUR_FOCUS_RING: u32 = 17;
pub const COLOUR_HEADER: u32 = 18;
pub const COLOUR_FAINT: u32 = 19;
pub const COLOUR_DIAGNOSTIC_RGB: u32 = 0xff00ff;

pub const PALETTE_RGB: [u32; 20] = [
    0xf1f5f9, 0xffffff, 0xe2e8f0, 0xcbd5e1, 0x0f172a, 0x475569, 0x1d4ed8, 0x1e40af, 0x1e3a8a, 0xffffff,
    0xdbeafe, 0xbfdbfe, 0x93c5fd, 0x15803d, 0xb91c1c, 0xe2e8f0, 0x94a3b8, 0xf59e0b, 0x0f172a, 0xa8b3c2,
];
pub const HOVER_VARIANT: [u32; 20] = [0, 2, 3, 3, 4, 5, 7, 8, 8, 9, 11, 12, 12, 13, 14, 15, 16, 17, 18, 19];
pub const PRESSED_VARIANT: [u32; 20] = [0, 3, 3, 3, 4, 5, 8, 8, 8, 9, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19];

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct Frame {
    pub viewport_width: u32,
    pub viewport_height: u32,
    pub node_count: u32,
    pub text_bytes: u32,
    pub input_count: u32,
    pub reserved: [u32; 3],
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct Node {
    pub parent: u32,
    pub kind: u32,
    pub state: u32,
    pub value: u32,
    pub column: u32,
    pub row: u32,
    pub column_span: u32,
    pub row_span: u32,
    pub grid_columns: u32,
    pub grid_rows: u32,
    pub gap: u32,
    pub padding: u32,
    pub column_tracks: u32,
    pub row_tracks: u32,
    pub text_start: u32,
    pub text_length: u32,
    pub fill_colour: u32,
    pub border_colour: u32,
    pub text_colour: u32,
    pub text_size: u32,
    pub radius: u32,
}

pub type Rect = [i32; 4];
pub type TrackList = [u32; MAX_GRID_TRACKS as usize];

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct Prim {
    pub bounds: Rect,
    pub clip: Rect,
    pub kind: u32,
    pub colour: u32,
    pub radius: u32,
    pub stroke: u32,
    pub text_start: u32,
    pub text_length: u32,
    pub text_scale: u32,
    pub icon: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct BinSummary {
    pub overflowed_tiles: u32,
    pub longest_list: u32,
    pub total_entries: u32,
    pub tile_count: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct InputEvent {
    pub kind: u32,
    pub x: i32,
    pub y: i32,
    pub key: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Pod, Zeroable)]
pub struct UiEvent {
    pub kind: u32,
    pub node: u32,
    pub value: u32,
    pub input_index: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Pod, Zeroable)]
pub struct HitState {
    pub captured: u32,
    pub hovered: u32,
    pub focused: u32,
    pub processed: u32,
}

impl HitState {
    pub fn initial() -> Self {
        HitState { captured: NO_NODE, hovered: NO_NODE, focused: NO_NODE, processed: 0 }
    }
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct FrameOutputs {
    pub rects: Vec<Rect>,
    pub clips: Vec<Rect>,
    pub node_status: Vec<u32>,
    pub prims: Vec<Prim>,
    pub tile_counts: Vec<u32>,
    pub tile_overflow: Vec<u32>,
    pub tile_entries: Vec<u32>,
    pub bin_summary: BinSummary,
    pub check_masks: Vec<u32>,
    pub check_counts: Vec<u32>,
    pub hit_targets: Vec<u32>,
    pub ui_events: Vec<UiEvent>,
    pub hit_state: HitState,
}

impl Default for HitState {
    fn default() -> Self {
        HitState::initial()
    }
}

pub fn wgsl_constants(source: &str) -> HashMap<String, Vec<i64>> {
    let mut constants = HashMap::new();
    let mut pending = String::new();
    for line in source.lines() {
        let line = line.trim();
        if pending.is_empty() && !line.starts_with("const ") {
            continue;
        }
        pending.push_str(line);
        pending.push(' ');
        if !line.ends_with(';') {
            continue;
        }
        if let Some((name, values)) = parse_constant(&pending) {
            constants.insert(name, values);
        }
        pending.clear();
    }
    constants
}

fn parse_constant(declaration: &str) -> Option<(String, Vec<i64>)> {
    let body = declaration.trim().strip_prefix("const ")?.trim_end().strip_suffix(';')?;
    let (head, expression) = body.split_once('=')?;
    let name = head.split(':').next()?.trim().to_string();
    let expression = expression.trim();
    let literals = match expression.find('(') {
        Some(open) if expression.starts_with("array") => &expression[open + 1..expression.rfind(')')?],
        _ => expression,
    };
    let values: Option<Vec<i64>> = literals.split(',').map(str::trim).filter(|s| !s.is_empty()).map(parse_integer).collect();
    Some((name, values?))
}

fn parse_integer(literal: &str) -> Option<i64> {
    let digits = literal.trim_end_matches(['u', 'i']);
    match digits.strip_prefix("0x") {
        Some(hex) => i64::from_str_radix(hex, 16).ok(),
        None => digits.parse().ok(),
    }
}

pub fn host_constants() -> Vec<(&'static str, Vec<i64>)> {
    let scalar = |value: i64| vec![value];
    let to_i64 = |values: &[u32]| values.iter().map(|&v| v as i64).collect::<Vec<_>>();
    let ints = |values: &[i32]| values.iter().map(|&v| v as i64).collect::<Vec<_>>();
    vec![
        ("MAX_NODES", scalar(MAX_NODES as i64)),
        ("PRIMS_PER_NODE", scalar(PRIMS_PER_NODE as i64)),
        ("MAX_PRIMS", scalar(MAX_PRIMS as i64)),
        ("MAX_DEPTH", scalar(MAX_DEPTH as i64)),
        ("MAX_GRID_TRACKS", scalar(MAX_GRID_TRACKS as i64)),
        ("MAX_TRACK_LISTS", scalar(MAX_TRACK_LISTS as i64)),
        ("MAX_FIXED_TRACK_UNITS", scalar(MAX_FIXED_TRACK_UNITS as i64)),
        ("MAX_FR_WEIGHT", scalar(MAX_FR_WEIGHT as i64)),
        ("MAX_VIEWPORT_WIDTH", scalar(MAX_VIEWPORT_WIDTH as i64)),
        ("MAX_VIEWPORT_HEIGHT", scalar(MAX_VIEWPORT_HEIGHT as i64)),
        ("TILE_SIZE_PX", scalar(TILE_SIZE_PX as i64)),
        ("MAX_TILE_COLUMNS", scalar(MAX_TILE_COLUMNS as i64)),
        ("MAX_TILE_ROWS", scalar(MAX_TILE_ROWS as i64)),
        ("MAX_TILES", scalar(MAX_TILES as i64)),
        ("TILE_LIST_CAP", scalar(TILE_LIST_CAP as i64)),
        ("MAX_TILE_ENTRIES", scalar(MAX_TILE_ENTRIES as i64)),
        ("MAX_TEXT_BYTES", scalar(MAX_TEXT_BYTES as i64)),
        ("MAX_TEXT_WORDS", scalar(MAX_TEXT_WORDS as i64)),
        ("MAX_INPUT_EVENTS", scalar(MAX_INPUT_EVENTS as i64)),
        ("WORKGROUP_SIZE", scalar(WORKGROUP_SIZE as i64)),
        ("NO_NODE", scalar(NO_NODE as i64)),
        ("NO_TRACK_LIST", scalar(NO_TRACK_LIST as i64)),
        ("TRACK_FR_FLAG", scalar(TRACK_FR_FLAG as i64)),
        ("KIND_COUNT", scalar(KIND_COUNT as i64)),
        ("KIND_ICON", scalar(KIND_ICON as i64)),
        ("KIND_BADGE", scalar(KIND_BADGE as i64)),
        ("KIND_LIST_ROW", scalar(KIND_LIST_ROW as i64)),
        ("KIND_TEXT_FIELD", scalar(KIND_TEXT_FIELD as i64)),
        ("KIND_SLIDER", scalar(KIND_SLIDER as i64)),
        ("STATE_SELECTED", scalar(STATE_SELECTED as i64)),
        ("STATE_CHECKED", scalar(STATE_CHECKED as i64)),
        ("STATE_DISABLED", scalar(STATE_DISABLED as i64)),
        ("NODE_INVALID_ANCESTOR", scalar(NODE_INVALID_ANCESTOR as i64)),
        ("NODE_BAD_TEXT", scalar(NODE_BAD_TEXT as i64)),
        ("CHECK_EMPTY", scalar(CHECK_EMPTY as i64)),
        ("CHECK_CONTRAST", scalar(CHECK_CONTRAST as i64)),
        ("CHECK_COUNTS_LEN", scalar(CHECK_COUNTS_LEN as i64)),
        ("UI_CANCEL", scalar(UI_CANCEL as i64)),
        ("INPUT_KEY", scalar(INPUT_KEY as i64)),
        ("SPACING_PX", ints(&SPACING_PX)),
        ("TRACK_UNIT_PX", scalar(TRACK_UNIT_PX as i64)),
        ("RADIUS_PX", ints(&RADIUS_PX)),
        ("RADIUS_PILL", scalar(RADIUS_PILL as i64)),
        ("TEXT_SCALE", ints(&TEXT_SCALE)),
        ("FONT_ADVANCE_PX", scalar(FONT_ADVANCE_PX as i64)),
        ("FONT_LINE_PX", scalar(FONT_LINE_PX as i64)),
        ("VALUE_MAX", scalar(VALUE_MAX as i64)),
        ("MIN_TAP_TARGET_PX", scalar(MIN_TAP_TARGET_PX as i64)),
        ("CONTRAST_MIN_X100", scalar(CONTRAST_MIN_X100 as i64)),
        ("TEXT_INSET_PX", scalar(TEXT_INSET_PX as i64)),
        ("BORDER_PX", scalar(BORDER_PX as i64)),
        ("FOCUS_RING_PX", scalar(FOCUS_RING_PX as i64)),
        ("DIVIDER_PX", scalar(DIVIDER_PX as i64)),
        ("CARET_WIDTH_PX", scalar(CARET_WIDTH_PX as i64)),
        ("TOGGLE_TRACK_WIDTH_PX", scalar(TOGGLE_TRACK_WIDTH_PX as i64)),
        ("TOGGLE_TRACK_HEIGHT_PX", scalar(TOGGLE_TRACK_HEIGHT_PX as i64)),
        ("TOGGLE_KNOB_INSET_PX", scalar(TOGGLE_KNOB_INSET_PX as i64)),
        ("CHECKBOX_SIZE_PX", scalar(CHECKBOX_SIZE_PX as i64)),
        ("CONTROL_LABEL_GAP_PX", scalar(CONTROL_LABEL_GAP_PX as i64)),
        ("SLIDER_TRACK_HEIGHT_PX", scalar(SLIDER_TRACK_HEIGHT_PX as i64)),
        ("SLIDER_KNOB_RADIUS_PX", scalar(SLIDER_KNOB_RADIUS_PX as i64)),
        ("PROGRESS_HEIGHT_PX", scalar(PROGRESS_HEIGHT_PX as i64)),
        ("ICON_SIZE_PX", scalar(ICON_SIZE_PX as i64)),
        ("ICON_STROKE_PX", scalar(ICON_STROKE_PX as i64)),
        ("HATCH_PERIOD_PX", scalar(HATCH_PERIOD_PX as i64)),
        ("COLOUR_NONE", scalar(COLOUR_NONE as i64)),
        ("PALETTE_SIZE", scalar(PALETTE_SIZE as i64)),
        ("COLOUR_FAINT", scalar(COLOUR_FAINT as i64)),
        ("COLOUR_HEADER", scalar(COLOUR_HEADER as i64)),
        ("COLOUR_DIAGNOSTIC_RGB", scalar(COLOUR_DIAGNOSTIC_RGB as i64)),
        ("PALETTE_RGB", to_i64(&PALETTE_RGB)),
        ("HOVER_VARIANT", to_i64(&HOVER_VARIANT)),
        ("PRESSED_VARIANT", to_i64(&PRESSED_VARIANT)),
        ("ICON_COUNT", scalar(ICON_COUNT as i64)),
        ("ICON_CHECK", scalar(ICON_CHECK as i64)),
        ("ICON_CHEVRON", scalar(ICON_CHEVRON as i64)),
        ("ICON_CROSS", scalar(ICON_CROSS as i64)),
        ("ICON_PLUS", scalar(ICON_PLUS as i64)),
        ("ICON_DOT", scalar(ICON_DOT as i64)),
        ("ALIGN_START", scalar(ALIGN_START as i64)),
        ("ALIGN_CENTRE", scalar(ALIGN_CENTRE as i64)),
        ("FIRST_PRINTABLE_CHAR", scalar(FIRST_PRINTABLE_CHAR as i64)),
        ("LAST_PRINTABLE_CHAR", scalar(LAST_PRINTABLE_CHAR as i64)),
        ("COLOUR_PRIMARY_HOVER", scalar(COLOUR_PRIMARY_HOVER as i64)),
        ("COLOUR_PRIMARY_PRESSED", scalar(COLOUR_PRIMARY_PRESSED as i64)),
        ("COLOUR_SECONDARY_HOVER", scalar(COLOUR_SECONDARY_HOVER as i64)),
        ("COLOUR_SECONDARY_PRESSED", scalar(COLOUR_SECONDARY_PRESSED as i64)),
        ("COLOUR_PRIMARY", scalar(COLOUR_PRIMARY as i64)),
        ("COLOUR_DISABLED_FILL", scalar(COLOUR_DISABLED_FILL as i64)),
        ("COLOUR_FOCUS_RING", scalar(COLOUR_FOCUS_RING as i64)),
        ("REPLACEMENT_CHAR", scalar(REPLACEMENT_CHAR as i64)),
    ]
}

pub fn verify_contract(common_wgsl: &str) -> Result<usize, String> {
    let parsed = wgsl_constants(common_wgsl);
    let host = host_constants();
    for (name, values) in &host {
        match parsed.get(*name) {
            Some(found) if found == values => {}
            Some(found) => return Err(format!("{name}: wgsl {found:?} host {values:?}")),
            None => return Err(format!("{name}: missing in common.wgsl")),
        }
    }
    Ok(host.len())
}

pub fn contrast_table(common_wgsl: &str) -> Vec<u32> {
    let parsed = wgsl_constants(common_wgsl);
    parsed["CONTRAST_X100"].iter().map(|&v| v as u32).collect()
}

fn channel_luminance(value: u32) -> f64 {
    let srgb = value as f64 / 255.0;
    if srgb <= 0.04045 { srgb / 12.92 } else { ((srgb + 0.055) / 1.055).powf(2.4) }
}

pub fn relative_luminance(rgb: u32) -> f64 {
    0.2126 * channel_luminance((rgb >> 16) & 255)
        + 0.7152 * channel_luminance((rgb >> 8) & 255)
        + 0.0722 * channel_luminance(rgb & 255)
}

pub fn contrast_ratio(first: u32, second: u32) -> f64 {
    let (a, b) = (relative_luminance(first), relative_luminance(second));
    (a.max(b) + 0.05) / (a.min(b) + 0.05)
}

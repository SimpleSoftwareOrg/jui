use crate::contract::*;
use crate::scene::Scene;

pub fn empty_rect() -> Rect {
    [0, 0, 0, 0]
}

pub fn rect_width(rect: Rect) -> i32 {
    rect[2] - rect[0]
}

pub fn rect_height(rect: Rect) -> i32 {
    rect[3] - rect[1]
}

pub fn rect_is_empty(rect: Rect) -> bool {
    rect[2] <= rect[0] || rect[3] <= rect[1]
}

pub fn intersect_rects(first: Rect, second: Rect) -> Rect {
    let joined = [first[0].max(second[0]), first[1].max(second[1]), first[2].min(second[2]), first[3].min(second[3])];
    if rect_is_empty(joined) { empty_rect() } else { joined }
}

pub fn rects_overlap(first: Rect, second: Rect) -> bool {
    !rect_is_empty(intersect_rects(first, second))
}

fn rect_contains_rect(outer: Rect, inner: Rect) -> bool {
    inner[0] >= outer[0] && inner[1] >= outer[1] && inner[2] <= outer[2] && inner[3] <= outer[3]
}

pub fn rect_contains_point(rect: Rect, x: i32, y: i32) -> bool {
    x >= rect[0] && x < rect[2] && y >= rect[1] && y < rect[3]
}

fn inset_rect(rect: Rect, horizontal: i32, vertical: i32) -> Rect {
    let inset = [rect[0] + horizontal, rect[1] + vertical, rect[2] - horizontal, rect[3] - vertical];
    [inset[0], inset[1], inset[2].max(inset[0]), inset[3].max(inset[1])]
}

fn centred_box(rect: Rect, width: i32, height: i32) -> Rect {
    let x = rect[0] + (rect_width(rect) - width) / 2;
    let y = rect[1] + (rect_height(rect) - height) / 2;
    [x, y, x + width, y + height]
}

pub fn is_interactive_kind(kind: u32) -> bool {
    matches!(kind, KIND_BUTTON | KIND_TOGGLE | KIND_CHECKBOX | KIND_SLIDER | KIND_TEXT_FIELD | KIND_LIST_ROW)
}

fn has_state(node: &Node, flag: u32) -> bool {
    node.state & flag != 0
}

fn is_palette_colour(colour: u32) -> bool {
    colour < PALETTE_SIZE
}

fn spacing_px(token: u32) -> i32 {
    SPACING_PX[token.min(SPACING_COUNT - 1) as usize]
}

fn text_scale(node: &Node) -> i32 {
    TEXT_SCALE[node.text_size.min(TEXT_SIZE_COUNT - 1) as usize]
}

fn text_run_width(node: &Node) -> i32 {
    node.text_length as i32 * FONT_ADVANCE_PX * text_scale(node)
}

fn text_run_height(node: &Node) -> i32 {
    FONT_LINE_PX * text_scale(node)
}

fn radius_px(token: u32, rect: Rect) -> u32 {
    let half_side = rect_width(rect).min(rect_height(rect)) / 2;
    if token == RADIUS_PILL {
        return half_side.max(0) as u32;
    }
    RADIUS_PX[token.min(RADIUS_COUNT - 1) as usize].clamp(0, half_side.max(0)) as u32
}

fn state_fill_colour(node: &Node) -> u32 {
    if !is_palette_colour(node.fill_colour) {
        return node.fill_colour;
    }
    if has_state(node, STATE_DISABLED) {
        return COLOUR_DISABLED_FILL;
    }
    if has_state(node, STATE_PRESSED) {
        return PRESSED_VARIANT[node.fill_colour as usize];
    }
    if has_state(node, STATE_HOVER) || has_state(node, STATE_SELECTED) {
        return HOVER_VARIANT[node.fill_colour as usize];
    }
    node.fill_colour
}

fn state_text_colour(node: &Node) -> u32 {
    if has_state(node, STATE_DISABLED) { COLOUR_DISABLED_TEXT } else { node.text_colour }
}

fn control_area_width(kind: u32) -> i32 {
    match kind {
        KIND_TOGGLE => TOGGLE_TRACK_WIDTH_PX + CONTROL_LABEL_GAP_PX,
        KIND_CHECKBOX => CHECKBOX_SIZE_PX + CONTROL_LABEL_GAP_PX,
        _ => 0,
    }
}

fn text_area(kind: u32, rect: Rect) -> Rect {
    let padded = inset_rect(rect, TEXT_INSET_PX, 0);
    if kind == KIND_TOGGLE || kind == KIND_CHECKBOX {
        let start = (padded[0] + control_area_width(kind)).min(padded[2]);
        return [start, padded[1], padded[2], padded[3]];
    }
    if kind == KIND_LIST_ROW {
        let end = (padded[2] - ICON_SIZE_PX - TEXT_INSET_PX).max(padded[0]);
        return [padded[0], padded[1], end, padded[3]];
    }
    padded
}

fn text_run_bounds(node: &Node, area: Rect) -> Rect {
    let width = text_run_width(node);
    let height = text_run_height(node);
    let y = area[1] + (rect_height(area) - height) / 2;
    let centred = node.kind == KIND_BUTTON || node.kind == KIND_BADGE;
    let x = if centred { area[0] + (rect_width(area) - width) / 2 } else { area[0] };
    [x, y, x + width, y + height]
}

fn text_fits(node: &Node, rect: Rect) -> bool {
    let area = text_area(node.kind, rect);
    text_run_width(node) <= rect_width(area) && text_run_height(node) <= rect_height(area)
}

fn slider_track(rect: Rect) -> Rect {
    let track = inset_rect(rect, SLIDER_KNOB_RADIUS_PX, 0);
    let y = track[1] + (rect_height(track) - SLIDER_TRACK_HEIGHT_PX) / 2;
    [track[0], y, track[2], y + SLIDER_TRACK_HEIGHT_PX]
}

pub fn slider_value_at(rect: Rect, x: i32) -> u32 {
    let track = slider_track(rect);
    let width = rect_width(track);
    if width <= 0 {
        return 0;
    }
    let offset = (x - track[0]).clamp(0, width);
    (offset * VALUE_MAX as i32 / width) as u32
}

fn slider_fill_width(rect: Rect, value: u32) -> i32 {
    rect_width(slider_track(rect)) * value.min(VALUE_MAX) as i32 / VALUE_MAX as i32
}

fn caret_index_at(node: &Node, rect: Rect, x: i32) -> u32 {
    let run = text_run_bounds(node, text_area(node.kind, rect));
    let advance = FONT_ADVANCE_PX * text_scale(node);
    let index = (x - run[0] + advance / 2) / advance;
    index.clamp(0, node.text_length as i32) as u32
}

struct Layout<'a> {
    scene: &'a Scene,
}

struct TrackSpan {
    offset: i32,
    size: i32,
}

impl Layout<'_> {
    fn node(&self, index: u32) -> &Node {
        &self.scene.nodes[index as usize]
    }

    fn track_entry(&self, list: u32, track: u32) -> u32 {
        if list == NO_TRACK_LIST {
            return TRACK_FR_FLAG | 1;
        }
        self.scene.track_lists.get(list as usize).map_or(0, |tracks| tracks[track as usize])
    }

    fn track_list_is_valid(&self, list: u32, count: u32) -> bool {
        if list == NO_TRACK_LIST {
            return true;
        }
        if list >= MAX_TRACK_LISTS {
            return false;
        }
        (0..count.min(MAX_GRID_TRACKS)).all(|track| {
            let entry = self.track_entry(list, track);
            let amount = entry & TRACK_AMOUNT_MASK;
            if entry & TRACK_FR_FLAG != 0 { amount != 0 && amount <= MAX_FR_WEIGHT } else { amount <= MAX_FIXED_TRACK_UNITS }
        })
    }

    fn grid_is_valid(&self, node: &Node) -> bool {
        let columns_ok = node.grid_columns >= 1 && node.grid_columns <= MAX_GRID_TRACKS;
        let rows_ok = node.grid_rows >= 1 && node.grid_rows <= MAX_GRID_TRACKS;
        let tokens_ok = node.gap < SPACING_COUNT && node.padding < SPACING_COUNT;
        columns_ok
            && rows_ok
            && tokens_ok
            && self.track_list_is_valid(node.column_tracks, node.grid_columns)
            && self.track_list_is_valid(node.row_tracks, node.grid_rows)
    }

    fn own_status(&self, index: u32) -> u32 {
        let node = self.node(index);
        let mut status = NODE_VALID;
        if node.kind >= KIND_COUNT {
            status |= NODE_BAD_KIND;
        }
        if !self.grid_is_valid(node) {
            status |= NODE_BAD_GRID;
        }
        let text_end = self.scene.frame().text_bytes.min(MAX_TEXT_BYTES);
        if !(node.text_start <= text_end && node.text_length <= text_end - node.text_start) {
            status |= NODE_BAD_TEXT;
        }
        if index != ROOT_NODE && node.parent < index && !slot_is_valid(node, self.node(node.parent)) {
            status |= NODE_BAD_SLOT;
        }
        status
    }

    fn ancestor_chain(&self, index: u32) -> (Vec<u32>, u32) {
        let mut members = Vec::new();
        let mut current = index;
        for _ in 0..MAX_DEPTH {
            members.push(current);
            if current == ROOT_NODE {
                return (members, NODE_VALID);
            }
            let parent = self.node(current).parent;
            if parent >= current {
                return (members, if current == index { NODE_BAD_ORDER } else { NODE_INVALID_ANCESTOR });
            }
            current = parent;
        }
        (members, NODE_TOO_DEEP)
    }

    fn fr_weight_total(&self, list: u32, count: u32) -> u32 {
        (0..count).map(|t| self.track_entry(list, t)).filter(|e| e & TRACK_FR_FLAG != 0).map(|e| e & TRACK_AMOUNT_MASK).sum()
    }

    fn fixed_px_total(&self, list: u32, count: u32) -> i32 {
        (0..count)
            .map(|t| self.track_entry(list, t))
            .filter(|e| e & TRACK_FR_FLAG == 0)
            .map(|e| (e & TRACK_AMOUNT_MASK) as i32 * TRACK_UNIT_PX)
            .sum()
    }

    fn track_span(&self, list: u32, count: u32, content: i32, gap: i32, first: u32, span: u32) -> TrackSpan {
        let available = (content - gap * (count - 1) as i32).max(0);
        let weight_total = self.fr_weight_total(list, count);
        let fr_space = (available - self.fixed_px_total(list, count)).max(0);
        let floor_share = |entry: u32| fr_space * (entry & TRACK_AMOUNT_MASK) as i32 / weight_total.max(1) as i32;
        let distributed: i32 =
            (0..count).map(|t| self.track_entry(list, t)).filter(|e| e & TRACK_FR_FLAG != 0).map(floor_share).sum();
        let leftover = fr_space - distributed;
        let mut fr_rank = 0;
        let mut cursor = 0;
        let mut result = TrackSpan { offset: 0, size: 0 };
        for track in 0..(first + span).min(MAX_GRID_TRACKS) {
            let entry = self.track_entry(list, track);
            let mut size = (entry & TRACK_AMOUNT_MASK) as i32 * TRACK_UNIT_PX;
            if entry & TRACK_FR_FLAG != 0 {
                size = floor_share(entry) + i32::from(fr_rank < leftover);
                fr_rank += 1;
            }
            if track == first {
                result.offset = cursor;
            }
            if track >= first {
                result.size += size + if track > first { gap } else { 0 };
            }
            cursor += size + gap;
        }
        result
    }

    fn child_rect(&self, parent: &Node, parent_rect: Rect, child: &Node) -> Rect {
        let padding = spacing_px(parent.padding);
        let gap = spacing_px(parent.gap);
        let content = inset_rect(parent_rect, padding, padding);
        let columns =
            self.track_span(parent.column_tracks, parent.grid_columns, rect_width(content), gap, child.column, child.column_span);
        let rows = self.track_span(parent.row_tracks, parent.grid_rows, rect_height(content), gap, child.row, child.row_span);
        let x = content[0] + columns.offset;
        let y = content[1] + rows.offset;
        [x, y, x + columns.size, y + rows.size]
    }

    fn place_node(&self, index: u32) -> (Rect, Rect, u32) {
        let (members, chain_status) = self.ancestor_chain(index);
        if chain_status != NODE_VALID {
            return (empty_rect(), empty_rect(), chain_status);
        }
        let frame = self.scene.frame();
        let mut rect = [0, 0, frame.viewport_width.min(MAX_VIEWPORT_WIDTH) as i32, frame.viewport_height.min(MAX_VIEWPORT_HEIGHT) as i32];
        let mut clip = rect;
        for &member in members.iter().rev() {
            let status = self.own_status(member);
            if status != NODE_VALID {
                let reported = if member == index { status } else { NODE_INVALID_ANCESTOR };
                return (empty_rect(), empty_rect(), reported);
            }
            if member != ROOT_NODE {
                let node = self.node(member);
                rect = self.child_rect(self.node(node.parent), rect, node);
                clip = intersect_rects(clip, rect);
            }
        }
        (rect, clip, NODE_VALID)
    }
}

fn slot_is_valid(node: &Node, parent: &Node) -> bool {
    let columns_ok =
        node.column_span >= 1 && node.column < parent.grid_columns && node.column_span <= parent.grid_columns - node.column;
    let rows_ok = node.row_span >= 1 && node.row < parent.grid_rows && node.row_span <= parent.grid_rows - node.row;
    columns_ok && rows_ok
}

fn none_prim() -> Prim {
    Prim::default()
}

fn box_prim(bounds: Rect, clip: Rect, colour: u32, radius: u32) -> Prim {
    Prim { bounds, clip, kind: PRIM_BOX, colour, radius, ..Prim::default() }
}

fn border_prim(bounds: Rect, clip: Rect, colour: u32, radius: u32, stroke: u32) -> Prim {
    Prim { bounds, clip, kind: PRIM_BORDER, colour, radius, stroke, ..Prim::default() }
}

fn icon_prim(bounds: Rect, clip: Rect, colour: u32, icon: u32) -> Prim {
    Prim { bounds, clip, kind: PRIM_ICON, colour, stroke: ICON_STROKE_PX, icon, ..Prim::default() }
}

fn text_prim(node: &Node, rect: Rect, clip: Rect, colour: u32) -> Prim {
    let area = text_area(node.kind, rect);
    Prim {
        bounds: text_run_bounds(node, area),
        clip: intersect_rects(clip, area),
        kind: PRIM_TEXT,
        colour,
        text_start: node.text_start,
        text_length: node.text_length,
        text_scale: text_scale(node) as u32,
        ..Prim::default()
    }
}

struct Batch(Vec<Prim>);

impl Batch {
    fn push(&mut self, prim: Prim) {
        if self.0.len() < PRIMS_PER_NODE as usize {
            self.0.push(prim);
        }
    }

    fn fill(&mut self, node: &Node, rect: Rect, clip: Rect) {
        if node.fill_colour != COLOUR_NONE {
            self.push(box_prim(rect, clip, state_fill_colour(node), radius_px(node.radius, rect)));
        }
    }

    fn border(&mut self, node: &Node, rect: Rect, clip: Rect) {
        let radius = radius_px(node.radius, rect);
        if has_state(node, STATE_FOCUSED) {
            self.push(border_prim(rect, clip, COLOUR_FOCUS_RING, radius, FOCUS_RING_PX));
        } else if node.border_colour != COLOUR_NONE {
            self.push(border_prim(rect, clip, node.border_colour, radius, BORDER_PX));
        }
    }

    fn text(&mut self, node: &Node, rect: Rect, clip: Rect) {
        if node.text_length > 0 {
            self.push(text_prim(node, rect, clip, state_text_colour(node)));
        }
    }
}

fn control_box(rect: Rect, width: i32, height: i32) -> Rect {
    let x = rect[0] + TEXT_INSET_PX;
    let y = rect[1] + (rect_height(rect) - height) / 2;
    [x, y, x + width, y + height]
}

fn on_off_colour(node: &Node, on_colour: u32, off_colour: u32) -> u32 {
    if has_state(node, STATE_DISABLED) {
        return COLOUR_DISABLED_FILL;
    }
    if has_state(node, STATE_CHECKED) { on_colour } else { off_colour }
}

fn component_prims(node: &Node, rect: Rect, clip: Rect) -> Vec<Prim> {
    let mut batch = Batch(Vec::new());
    match node.kind {
        KIND_TOGGLE => {
            let track = control_box(rect, TOGGLE_TRACK_WIDTH_PX, TOGGLE_TRACK_HEIGHT_PX);
            let knob_size = TOGGLE_TRACK_HEIGHT_PX - 2 * TOGGLE_KNOB_INSET_PX;
            let knob_x = if has_state(node, STATE_CHECKED) {
                track[2] - TOGGLE_KNOB_INSET_PX - knob_size
            } else {
                track[0] + TOGGLE_KNOB_INSET_PX
            };
            let knob_y = track[1] + TOGGLE_KNOB_INSET_PX;
            let knob = [knob_x, knob_y, knob_x + knob_size, knob_y + knob_size];
            batch.push(box_prim(track, clip, on_off_colour(node, COLOUR_PRIMARY, COLOUR_BORDER), radius_px(RADIUS_PILL, track)));
            batch.push(box_prim(knob, clip, COLOUR_SURFACE, radius_px(RADIUS_PILL, knob)));
            batch.border(node, track, clip);
            batch.text(node, rect, clip);
        }
        KIND_CHECKBOX => {
            let tick_box = control_box(rect, CHECKBOX_SIZE_PX, CHECKBOX_SIZE_PX);
            let radius = radius_px(node.radius, tick_box);
            batch.push(box_prim(tick_box, clip, on_off_colour(node, COLOUR_PRIMARY, COLOUR_SURFACE), radius));
            let focused = has_state(node, STATE_FOCUSED);
            let ring_colour = if focused { COLOUR_FOCUS_RING } else { COLOUR_BORDER };
            let ring_stroke = if focused { FOCUS_RING_PX } else { BORDER_PX };
            batch.push(border_prim(tick_box, clip, ring_colour, radius, ring_stroke));
            if has_state(node, STATE_CHECKED) {
                batch.push(icon_prim(tick_box, clip, COLOUR_ON_PRIMARY, ICON_CHECK));
            }
            batch.text(node, rect, clip);
        }
        KIND_SLIDER => {
            let track = slider_track(rect);
            let fill_end = track[0] + slider_fill_width(rect, node.value);
            let centre_y = track[1] + SLIDER_TRACK_HEIGHT_PX / 2;
            let knob = [
                fill_end - SLIDER_KNOB_RADIUS_PX,
                centre_y - SLIDER_KNOB_RADIUS_PX,
                fill_end + SLIDER_KNOB_RADIUS_PX,
                centre_y + SLIDER_KNOB_RADIUS_PX,
            ];
            let fill = [track[0], track[1], fill_end, track[3]];
            let value_colour = if has_state(node, STATE_DISABLED) { COLOUR_DISABLED_TEXT } else { COLOUR_PRIMARY };
            let ring_colour = if has_state(node, STATE_FOCUSED) { COLOUR_FOCUS_RING } else { value_colour };
            batch.push(box_prim(track, clip, COLOUR_BORDER, radius_px(RADIUS_PILL, track)));
            batch.push(box_prim(fill, clip, value_colour, radius_px(RADIUS_PILL, track)));
            batch.push(box_prim(knob, clip, COLOUR_SURFACE, radius_px(RADIUS_PILL, knob)));
            batch.push(border_prim(knob, clip, ring_colour, radius_px(RADIUS_PILL, knob), FOCUS_RING_PX));
        }
        KIND_PROGRESS => {
            let bar = centred_box(rect, rect_width(rect), PROGRESS_HEIGHT_PX);
            let fill_end = bar[0] + rect_width(bar) * node.value.min(VALUE_MAX) as i32 / VALUE_MAX as i32;
            let fill = [bar[0], bar[1], fill_end, bar[3]];
            batch.push(box_prim(bar, clip, COLOUR_SURFACE_ALT, radius_px(RADIUS_PILL, bar)));
            batch.push(box_prim(fill, clip, COLOUR_SUCCESS, radius_px(RADIUS_PILL, bar)));
        }
        KIND_TEXT_FIELD => {
            batch.fill(node, rect, clip);
            batch.border(node, rect, clip);
            batch.text(node, rect, clip);
            if has_state(node, STATE_FOCUSED) {
                let run = text_run_bounds(node, text_area(node.kind, rect));
                let caret_x = run[0] + node.value.min(node.text_length) as i32 * FONT_ADVANCE_PX * text_scale(node);
                let caret = [caret_x, run[1], caret_x + CARET_WIDTH_PX, run[3]];
                batch.push(box_prim(caret, intersect_rects(clip, rect), node.text_colour, 0));
            }
        }
        KIND_LIST_ROW => {
            batch.fill(node, rect, clip);
            batch.text(node, rect, clip);
            let padded = inset_rect(rect, TEXT_INSET_PX, 0);
            let chevron = centred_box([padded[2] - ICON_SIZE_PX, rect[1], padded[2], rect[3]], ICON_SIZE_PX, ICON_SIZE_PX);
            batch.push(icon_prim(chevron, clip, COLOUR_TEXT_MUTED, ICON_CHEVRON));
            let rule_colour = if node.border_colour == COLOUR_NONE { COLOUR_BORDER } else { node.border_colour };
            batch.push(box_prim([rect[0], rect[3] - DIVIDER_PX, rect[2], rect[3]], clip, rule_colour, 0));
        }
        KIND_DIVIDER => {
            let line = centred_box(rect, rect_width(rect), DIVIDER_PX);
            let colour = if node.fill_colour == COLOUR_NONE { COLOUR_BORDER } else { node.fill_colour };
            batch.push(box_prim(line, clip, colour, 0));
        }
        KIND_ICON => {
            batch.fill(node, rect, clip);
            let side = rect_width(rect).min(rect_height(rect)).min(ICON_SIZE_PX * text_scale(node));
            batch.push(icon_prim(centred_box(rect, side, side), clip, node.text_colour, node.value));
        }
        _ => {
            batch.fill(node, rect, clip);
            batch.border(node, rect, clip);
            batch.text(node, rect, clip);
        }
    }
    batch.0
}

fn draws_text(kind: u32) -> bool {
    !matches!(kind, KIND_SLIDER | KIND_PROGRESS | KIND_DIVIDER | KIND_ICON)
}

fn is_colour_token(colour: u32) -> bool {
    colour == COLOUR_NONE || is_palette_colour(colour)
}

fn value_in_range(node: &Node) -> bool {
    match node.kind {
        KIND_SLIDER | KIND_PROGRESS => node.value <= VALUE_MAX,
        KIND_TEXT_FIELD => node.value <= node.text_length,
        KIND_ICON => node.value < ICON_COUNT,
        _ => true,
    }
}

fn uses_only_tokens(node: &Node) -> bool {
    is_colour_token(node.fill_colour)
        && is_colour_token(node.border_colour)
        && is_colour_token(node.text_colour)
        && node.text_size < TEXT_SIZE_COUNT
        && node.radius < RADIUS_COUNT
        && value_in_range(node)
}

pub struct Reference<'a> {
    scene: &'a Scene,
    contrast: &'a [u32],
    pub out: FrameOutputs,
}

impl<'a> Reference<'a> {
    pub fn run(scene: &'a Scene, contrast: &'a [u32]) -> FrameOutputs {
        let mut reference = Reference { scene, contrast, out: FrameOutputs::default() };
        reference.layout();
        reference.emit();
        reference.bin();
        reference.check();
        reference.hit();
        reference.out
    }

    fn node_count(&self) -> u32 {
        self.scene.frame().node_count.min(MAX_NODES)
    }

    fn layout(&mut self) {
        let layout = Layout { scene: self.scene };
        for index in 0..self.node_count() {
            let (rect, clip, status) = layout.place_node(index);
            self.out.rects.push(rect);
            self.out.clips.push(clip);
            self.out.node_status.push(status);
        }
    }

    fn emit(&mut self) {
        for index in 0..self.node_count() as usize {
            let prims = if self.out.node_status[index] == NODE_VALID {
                component_prims(&self.scene.nodes[index], self.out.rects[index], self.out.clips[index])
            } else {
                Vec::new()
            };
            for slot in 0..PRIMS_PER_NODE as usize {
                self.out.prims.push(prims.get(slot).copied().unwrap_or_else(none_prim));
            }
        }
    }

    fn bin(&mut self) {
        let frame = self.scene.frame();
        let columns = frame.viewport_width.min(MAX_VIEWPORT_WIDTH).div_ceil(TILE_SIZE_PX);
        let rows = frame.viewport_height.min(MAX_VIEWPORT_HEIGHT).div_ceil(TILE_SIZE_PX);
        let tile_count = (columns * rows).min(MAX_TILES);
        let mut summary = BinSummary { tile_count, ..BinSummary::default() };
        for tile in 0..tile_count {
            let x = ((tile % columns) * TILE_SIZE_PX) as i32;
            let y = ((tile / columns) * TILE_SIZE_PX) as i32;
            let area = [x, y, x + TILE_SIZE_PX as i32, y + TILE_SIZE_PX as i32];
            let mut entries = Vec::new();
            let mut overflow = 0;
            for (index, prim) in self.out.prims.iter().enumerate() {
                if prim.kind == PRIM_NONE || !rects_overlap(intersect_rects(prim.bounds, prim.clip), area) {
                    continue;
                }
                if entries.len() == TILE_LIST_CAP as usize {
                    overflow = 1;
                    break;
                }
                entries.push(index as u32);
            }
            let count = entries.len() as u32;
            entries.resize(TILE_LIST_CAP as usize, NO_PRIM);
            self.out.tile_entries.extend(entries);
            self.out.tile_counts.push(count);
            self.out.tile_overflow.push(overflow);
            summary.overflowed_tiles += overflow;
            summary.longest_list = summary.longest_list.max(count);
            summary.total_entries += count;
        }
        self.out.bin_summary = summary;
    }

    fn overlaps_sibling(&self, index: u32, rect: Rect) -> bool {
        if index == ROOT_NODE || rect_is_empty(rect) {
            return false;
        }
        let parent = self.scene.nodes[index as usize].parent;
        (parent + 1..self.node_count()).any(|sibling| {
            sibling != index
                && self.scene.nodes[sibling as usize].parent == parent
                && self.out.node_status[sibling as usize] == NODE_VALID
                && rects_overlap(rect, self.out.rects[sibling as usize])
        })
    }

    fn background_colour(&self, index: u32) -> u32 {
        let mut current = index;
        for _ in 0..MAX_DEPTH {
            let node = &self.scene.nodes[current as usize];
            if node.fill_colour != COLOUR_NONE {
                return state_fill_colour(node);
            }
            if current == ROOT_NODE {
                break;
            }
            current = node.parent;
        }
        COLOUR_PAGE
    }

    fn fails_contrast(&self, index: u32) -> bool {
        let node = &self.scene.nodes[index as usize];
        if !draws_text(node.kind) || node.text_length == 0 || has_state(node, STATE_DISABLED) {
            return false;
        }
        let text = state_text_colour(node);
        let background = self.background_colour(index);
        if !is_palette_colour(text) || !is_palette_colour(background) {
            return false;
        }
        self.contrast[(text * PALETTE_SIZE + background) as usize] < CONTRAST_MIN_X100
    }

    fn check_node(&self, index: u32) -> u32 {
        if self.out.node_status[index as usize] != NODE_VALID {
            return CHECK_INVALID;
        }
        let node = &self.scene.nodes[index as usize];
        let rect = self.out.rects[index as usize];
        let mut mask = 0;
        if rect_is_empty(rect) {
            mask |= CHECK_EMPTY;
        }
        if index != ROOT_NODE && !rect_contains_rect(self.out.rects[node.parent as usize], rect) {
            mask |= CHECK_OUTSIDE_PARENT;
        }
        if draws_text(node.kind) && node.text_length > 0 && !text_fits(node, rect) {
            mask |= CHECK_TEXT_OVERFLOW;
        }
        if is_interactive_kind(node.kind) && (rect_width(rect) < MIN_TAP_TARGET_PX || rect_height(rect) < MIN_TAP_TARGET_PX) {
            mask |= CHECK_TAP_TARGET;
        }
        if self.overlaps_sibling(index, rect) {
            mask |= CHECK_SIBLING_OVERLAP;
        }
        if !uses_only_tokens(node) {
            mask |= CHECK_TOKEN;
        }
        if self.fails_contrast(index) {
            mask |= CHECK_CONTRAST;
        }
        mask
    }

    fn check(&mut self) {
        let mut counts = vec![0u32; CHECK_COUNTS_LEN as usize];
        for index in 0..self.node_count() {
            let mask = self.check_node(index);
            for bit in 0..CHECK_KIND_COUNT {
                counts[bit as usize] += (mask >> bit) & 1;
            }
            counts[CHECK_KIND_COUNT as usize] += u32::from(mask != 0);
            self.out.check_masks.push(mask);
        }
        self.out.check_counts = counts;
    }

    fn accepts_pointer(&self, index: u32) -> bool {
        let node = &self.scene.nodes[index as usize];
        self.out.node_status[index as usize] == NODE_VALID && is_interactive_kind(node.kind) && !has_state(node, STATE_DISABLED)
    }

    fn topmost_target(&self, x: i32, y: i32) -> u32 {
        (0..self.node_count())
            .rev()
            .find(|&index| self.accepts_pointer(index) && rect_contains_point(self.out.clips[index as usize], x, y))
            .unwrap_or(NO_NODE)
    }

    fn hit(&mut self) {
        let scene = self.scene;
        let inputs = &scene.inputs[..scene.frame().input_count.min(MAX_INPUT_EVENTS) as usize];
        self.out.hit_targets = inputs
            .iter()
            .map(|input| {
                let pointer = matches!(input.kind, INPUT_POINTER_DOWN | INPUT_POINTER_MOVE | INPUT_POINTER_UP);
                if pointer { self.topmost_target(input.x, input.y) } else { NO_NODE }
            })
            .collect();
        let live = |index: u32| if index < self.node_count() { index } else { NO_NODE };
        let initial = scene.hit_state;
        let mut state = HitState {
            captured: live(initial.captured),
            hovered: live(initial.hovered),
            focused: live(initial.focused),
            processed: initial.processed,
        };
        let mut events = Vec::new();
        for (input_index, input) in inputs.iter().enumerate() {
            let target = self.out.hit_targets[input_index];
            events.push(self.fold_one(&mut state, input, target, input_index as u32));
        }
        state.processed = state.processed.wrapping_add(inputs.len() as u32);
        self.out.ui_events = events;
        self.out.hit_state = state;
    }

    fn fold_one(&self, state: &mut HitState, input: &InputEvent, target: u32, input_index: u32) -> UiEvent {
        let event = |kind, node, value| UiEvent { kind, node, value, input_index };
        let nothing = event(UI_NONE, NO_NODE, 0);
        let nodes = &self.scene.nodes;
        let rects = &self.out.rects;
        match input.kind {
            INPUT_POINTER_DOWN => {
                if target == NO_NODE {
                    state.focused = NO_NODE;
                    return nothing;
                }
                state.captured = target;
                state.focused = target;
                let node = &nodes[target as usize];
                match node.kind {
                    KIND_SLIDER => event(UI_DRAG_VALUE, target, slider_value_at(rects[target as usize], input.x)),
                    KIND_TEXT_FIELD => event(UI_FOCUS, target, caret_index_at(node, rects[target as usize], input.x)),
                    _ => event(UI_PRESS, target, 0),
                }
            }
            INPUT_POINTER_MOVE => {
                let captured = state.captured;
                if captured != NO_NODE {
                    if nodes[captured as usize].kind == KIND_SLIDER {
                        return event(UI_DRAG_VALUE, captured, slider_value_at(rects[captured as usize], input.x));
                    }
                    return nothing;
                }
                if target == state.hovered {
                    return nothing;
                }
                state.hovered = target;
                event(UI_HOVER, target, 0)
            }
            INPUT_POINTER_UP => {
                let captured = state.captured;
                if captured == NO_NODE {
                    return nothing;
                }
                state.captured = NO_NODE;
                if target != captured {
                    return event(UI_CANCEL, captured, 0);
                }
                let node = &nodes[captured as usize];
                let value = match node.kind {
                    KIND_TOGGLE | KIND_CHECKBOX => u32::from(!has_state(node, STATE_CHECKED)),
                    KIND_SLIDER => slider_value_at(rects[captured as usize], input.x),
                    _ => 0,
                };
                event(UI_ACTIVATE, captured, value)
            }
            INPUT_KEY => {
                if state.focused == NO_NODE {
                    return nothing;
                }
                event(UI_KEY, state.focused, input.key)
            }
            _ => nothing,
        }
    }
}

pub fn node_centre(rect: Rect) -> (i32, i32) {
    ((rect[0] + rect[2]) / 2, (rect[1] + rect[3]) / 2)
}

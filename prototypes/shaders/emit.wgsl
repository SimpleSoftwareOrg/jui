// emit.wgsl: each node writes its primitives into the fixed slots prims[node * PRIMS_PER_NODE + k].

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var<storage, read> nodes: array<Node>;
@group(0) @binding(3) var<storage, read> rects: array<vec4<i32>>;
@group(0) @binding(4) var<storage, read> clips: array<vec4<i32>>;
@group(0) @binding(5) var<storage, read> node_status: array<u32>;
@group(0) @binding(6) var<storage, read_write> prims: array<Prim>;

struct PrimBatch {
    prims: array<Prim, PRIMS_PER_NODE>,
    count: u32,
}

fn none_prim() -> Prim {
    return Prim(empty_rect(), empty_rect(), PRIM_NONE, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
}

fn box_prim(bounds: vec4<i32>, clip: vec4<i32>, colour: u32, radius: u32) -> Prim {
    return Prim(bounds, clip, PRIM_BOX, colour, radius, 0u, 0u, 0u, 0u, 0u);
}

fn border_prim(bounds: vec4<i32>, clip: vec4<i32>, colour: u32, radius: u32, stroke: u32) -> Prim {
    return Prim(bounds, clip, PRIM_BORDER, colour, radius, stroke, 0u, 0u, 0u, 0u);
}

fn icon_prim(bounds: vec4<i32>, clip: vec4<i32>, colour: u32, icon: u32) -> Prim {
    return Prim(bounds, clip, PRIM_ICON, colour, 0u, ICON_STROKE_PX, 0u, 0u, 0u, icon);
}

fn text_prim(node: Node, rect: vec4<i32>, clip: vec4<i32>, colour: u32) -> Prim {
    let area = text_area(node.kind, rect);
    let bounds = text_run_bounds(node, area);
    return Prim(bounds, intersect_rects(clip, area), PRIM_TEXT, colour, 0u, 0u, node.text_start,
                node.text_length, u32(text_scale(node)), 0u);
}

fn push(batch: ptr<function, PrimBatch>, prim: Prim) {
    if (*batch).count < PRIMS_PER_NODE {
        (*batch).prims[(*batch).count] = prim;
        (*batch).count += 1u;
    }
}

fn empty_batch() -> PrimBatch {
    var batch: PrimBatch;
    batch.count = 0u;
    return batch;
}

fn push_fill(batch: ptr<function, PrimBatch>, node: Node, rect: vec4<i32>, clip: vec4<i32>) {
    if node.fill_colour != COLOUR_NONE {
        push(batch, box_prim(rect, clip, state_fill_colour(node), radius_px(node.radius, rect)));
    }
}

fn push_border(batch: ptr<function, PrimBatch>, node: Node, rect: vec4<i32>, clip: vec4<i32>) {
    let radius = radius_px(node.radius, rect);
    if has_state(node, STATE_FOCUSED) {
        push(batch, border_prim(rect, clip, COLOUR_FOCUS_RING, radius, FOCUS_RING_PX));
    } else if node.border_colour != COLOUR_NONE {
        push(batch, border_prim(rect, clip, node.border_colour, radius, BORDER_PX));
    }
}

fn push_text(batch: ptr<function, PrimBatch>, node: Node, rect: vec4<i32>, clip: vec4<i32>) {
    if node.text_length > 0u {
        push(batch, text_prim(node, rect, clip, state_text_colour(node)));
    }
}

fn control_box(rect: vec4<i32>, width: i32, height: i32) -> vec4<i32> {
    let x = rect.x + TEXT_INSET_PX;
    let y = rect.y + (rect_height(rect) - height) / 2;
    return vec4<i32>(x, y, x + width, y + height);
}

fn on_off_colour(node: Node, on_colour: u32, off_colour: u32) -> u32 {
    if has_state(node, STATE_DISABLED) {
        return COLOUR_DISABLED_FILL;
    }
    return select(off_colour, on_colour, has_state(node, STATE_CHECKED));
}

fn panel_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    push_fill(&batch, node, rect, clip);
    push_border(&batch, node, rect, clip);
    push_text(&batch, node, rect, clip);
    return batch;
}

fn toggle_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    let track = control_box(rect, TOGGLE_TRACK_WIDTH_PX, TOGGLE_TRACK_HEIGHT_PX);
    let knob_size = TOGGLE_TRACK_HEIGHT_PX - 2 * TOGGLE_KNOB_INSET_PX;
    var knob_x = track.x + TOGGLE_KNOB_INSET_PX;
    if has_state(node, STATE_CHECKED) {
        knob_x = track.z - TOGGLE_KNOB_INSET_PX - knob_size;
    }
    let knob_y = track.y + TOGGLE_KNOB_INSET_PX;
    let knob = vec4<i32>(knob_x, knob_y, knob_x + knob_size, knob_y + knob_size);
    push(&batch, box_prim(track, clip, on_off_colour(node, COLOUR_PRIMARY, COLOUR_BORDER), radius_px(RADIUS_PILL, track)));
    push(&batch, box_prim(knob, clip, COLOUR_SURFACE, radius_px(RADIUS_PILL, knob)));
    push_border(&batch, node, track, clip);
    push_text(&batch, node, rect, clip);
    return batch;
}

fn checkbox_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    let tick_box = control_box(rect, CHECKBOX_SIZE_PX, CHECKBOX_SIZE_PX);
    let radius = radius_px(node.radius, tick_box);
    push(&batch, box_prim(tick_box, clip, on_off_colour(node, COLOUR_PRIMARY, COLOUR_SURFACE), radius));
    let ring_colour = select(COLOUR_BORDER, COLOUR_FOCUS_RING, has_state(node, STATE_FOCUSED));
    let ring_stroke = select(BORDER_PX, FOCUS_RING_PX, has_state(node, STATE_FOCUSED));
    push(&batch, border_prim(tick_box, clip, ring_colour, radius, ring_stroke));
    if has_state(node, STATE_CHECKED) {
        push(&batch, icon_prim(tick_box, clip, COLOUR_ON_PRIMARY, ICON_CHECK));
    }
    push_text(&batch, node, rect, clip);
    return batch;
}

fn slider_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    let track = slider_track(rect);
    let fill_end = track.x + slider_fill_width(rect, node.value);
    let centre_y = track.y + SLIDER_TRACK_HEIGHT_PX / 2;
    let knob = vec4<i32>(fill_end - SLIDER_KNOB_RADIUS_PX, centre_y - SLIDER_KNOB_RADIUS_PX,
                         fill_end + SLIDER_KNOB_RADIUS_PX, centre_y + SLIDER_KNOB_RADIUS_PX);
    let fill = vec4<i32>(track.x, track.y, fill_end, track.w);
    let value_colour = select(COLOUR_PRIMARY, COLOUR_DISABLED_TEXT, has_state(node, STATE_DISABLED));
    let ring_colour = select(value_colour, COLOUR_FOCUS_RING, has_state(node, STATE_FOCUSED));
    push(&batch, box_prim(track, clip, COLOUR_BORDER, radius_px(RADIUS_PILL, track)));
    push(&batch, box_prim(fill, clip, value_colour, radius_px(RADIUS_PILL, track)));
    push(&batch, box_prim(knob, clip, COLOUR_SURFACE, radius_px(RADIUS_PILL, knob)));
    push(&batch, border_prim(knob, clip, ring_colour, radius_px(RADIUS_PILL, knob), FOCUS_RING_PX));
    return batch;
}

fn progress_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    let bar = centred_box(rect, rect_width(rect), PROGRESS_HEIGHT_PX);
    let fill_end = bar.x + rect_width(bar) * i32(min(node.value, VALUE_MAX)) / i32(VALUE_MAX);
    let fill = vec4<i32>(bar.x, bar.y, fill_end, bar.w);
    push(&batch, box_prim(bar, clip, COLOUR_SURFACE_ALT, radius_px(RADIUS_PILL, bar)));
    push(&batch, box_prim(fill, clip, COLOUR_SUCCESS, radius_px(RADIUS_PILL, bar)));
    return batch;
}

fn text_field_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    push_fill(&batch, node, rect, clip);
    push_border(&batch, node, rect, clip);
    push_text(&batch, node, rect, clip);
    if has_state(node, STATE_FOCUSED) {
        let area = text_area(node.kind, rect);
        let run = text_run_bounds(node, area);
        let caret_x = run.x + i32(min(node.value, node.text_length)) * FONT_ADVANCE_PX * text_scale(node);
        let caret = vec4<i32>(caret_x, run.y, caret_x + CARET_WIDTH_PX, run.w);
        push(&batch, box_prim(caret, intersect_rects(clip, rect), node.text_colour, 0u));
    }
    return batch;
}

fn list_row_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    push_fill(&batch, node, rect, clip);
    push_text(&batch, node, rect, clip);
    let padded = inset_rect(rect, TEXT_INSET_PX, 0);
    let chevron = centred_box(vec4<i32>(padded.z - ICON_SIZE_PX, rect.y, padded.z, rect.w), ICON_SIZE_PX, ICON_SIZE_PX);
    push(&batch, icon_prim(chevron, clip, COLOUR_TEXT_MUTED, ICON_CHEVRON));
    let rule_colour = select(node.border_colour, COLOUR_BORDER, node.border_colour == COLOUR_NONE);
    push(&batch, box_prim(vec4<i32>(rect.x, rect.w - DIVIDER_PX, rect.z, rect.w), clip, rule_colour, 0u));
    return batch;
}

fn divider_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    let line = centred_box(rect, rect_width(rect), DIVIDER_PX);
    let colour = select(node.fill_colour, COLOUR_BORDER, node.fill_colour == COLOUR_NONE);
    push(&batch, box_prim(line, clip, colour, 0u));
    return batch;
}

fn icon_node_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    var batch = empty_batch();
    push_fill(&batch, node, rect, clip);
    let side = min(min(rect_width(rect), rect_height(rect)), ICON_SIZE_PX * text_scale(node));
    push(&batch, icon_prim(centred_box(rect, side, side), clip, node.text_colour, node.value));
    return batch;
}

fn component_prims(node: Node, rect: vec4<i32>, clip: vec4<i32>) -> PrimBatch {
    switch node.kind {
        case KIND_TOGGLE: { return toggle_prims(node, rect, clip); }
        case KIND_CHECKBOX: { return checkbox_prims(node, rect, clip); }
        case KIND_SLIDER: { return slider_prims(node, rect, clip); }
        case KIND_PROGRESS: { return progress_prims(node, rect, clip); }
        case KIND_TEXT_FIELD: { return text_field_prims(node, rect, clip); }
        case KIND_LIST_ROW: { return list_row_prims(node, rect, clip); }
        case KIND_DIVIDER: { return divider_prims(node, rect, clip); }
        case KIND_ICON: { return icon_node_prims(node, rect, clip); }
        default: { return panel_prims(node, rect, clip); }
    }
}

@compute @workgroup_size(64)
fn emit_prims(@builtin(global_invocation_id) id: vec3<u32>) {
    let index = id.x;
    if index >= live_node_count(frame) {
        return;
    }
    var batch = empty_batch();
    if node_status[index] == NODE_VALID {
        batch = component_prims(nodes[index], rects[index], clips[index]);
    }
    for (var slot = 0u; slot < PRIMS_PER_NODE; slot++) {
        var prim = none_prim();
        if slot < batch.count {
            prim = batch.prims[slot];
        }
        prims[index * PRIMS_PER_NODE + slot] = prim;
    }
}

// check.wgsl: frame invariants as a gate; one invocation per node writes its failure bitmask.

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var<storage, read> nodes: array<Node>;
@group(0) @binding(3) var<storage, read> rects: array<vec4<i32>>;
@group(0) @binding(5) var<storage, read> node_status: array<u32>;
@group(0) @binding(12) var<storage, read_write> check_masks: array<u32>;
@group(0) @binding(13) var<storage, read_write> check_counts: array<u32, CHECK_COUNTS_LEN>;

fn draws_text(kind: u32) -> bool {
    return kind != KIND_SLIDER && kind != KIND_PROGRESS && kind != KIND_DIVIDER && kind != KIND_ICON;
}

fn is_colour_token(colour: u32) -> bool {
    return colour == COLOUR_NONE || is_palette_colour(colour);
}

fn value_in_range(node: Node) -> bool {
    if node.kind == KIND_SLIDER || node.kind == KIND_PROGRESS {
        return node.value <= VALUE_MAX;
    }
    if node.kind == KIND_TEXT_FIELD {
        return node.value <= node.text_length;
    }
    if node.kind == KIND_ICON {
        return node.value < ICON_COUNT;
    }
    return true;
}

fn uses_only_tokens(node: Node) -> bool {
    let colours_ok = is_colour_token(node.fill_colour) && is_colour_token(node.border_colour)
        && is_colour_token(node.text_colour);
    return colours_ok && node.text_size < TEXT_SIZE_COUNT && node.radius < RADIUS_COUNT && value_in_range(node);
}

fn overlaps_sibling(index: u32, rect: vec4<i32>) -> bool {
    if index == ROOT_NODE || rect_is_empty(rect) {
        return false;
    }
    let parent = nodes[index].parent;
    let count = live_node_count(frame);
    for (var sibling = parent + 1u; sibling < MAX_NODES; sibling++) {
        if sibling >= count {
            break;
        }
        if sibling == index || nodes[sibling].parent != parent || node_status[sibling] != NODE_VALID {
            continue;
        }
        if rects_overlap(rect, rects[sibling]) {
            return true;
        }
    }
    return false;
}

fn background_colour(index: u32) -> u32 {
    var current = index;
    for (var step = 0u; step < MAX_DEPTH; step++) {
        let node = nodes[current];
        if node.fill_colour != COLOUR_NONE {
            return state_fill_colour(node);
        }
        if current == ROOT_NODE {
            break;
        }
        current = node.parent;
    }
    return COLOUR_PAGE;
}

fn fails_contrast(index: u32) -> bool {
    let node = nodes[index];
    if !draws_text(node.kind) || node.text_length == 0u || has_state(node, STATE_DISABLED) {
        return false;
    }
    let text = state_text_colour(node);
    let background = background_colour(index);
    if !is_palette_colour(text) || !is_palette_colour(background) {
        return false;
    }
    return CONTRAST_X100[text * PALETTE_SIZE + background] < CONTRAST_MIN_X100;
}

fn check_node(index: u32) -> u32 {
    if node_status[index] != NODE_VALID {
        return CHECK_INVALID;
    }
    let node = nodes[index];
    let rect = rects[index];
    var mask = 0u;
    if rect_is_empty(rect) {
        mask |= CHECK_EMPTY;
    }
    if index != ROOT_NODE && !rect_contains_rect(rects[node.parent], rect) {
        mask |= CHECK_OUTSIDE_PARENT;
    }
    if draws_text(node.kind) && node.text_length > 0u && !text_fits(node, rect) {
        mask |= CHECK_TEXT_OVERFLOW;
    }
    let too_small = rect_width(rect) < MIN_TAP_TARGET_PX || rect_height(rect) < MIN_TAP_TARGET_PX;
    if is_interactive_kind(node.kind) && too_small {
        mask |= CHECK_TAP_TARGET;
    }
    if overlaps_sibling(index, rect) {
        mask |= CHECK_SIBLING_OVERLAP;
    }
    if !uses_only_tokens(node) {
        mask |= CHECK_TOKEN;
    }
    if fails_contrast(index) {
        mask |= CHECK_CONTRAST;
    }
    return mask;
}

@compute @workgroup_size(64)
fn check_nodes(@builtin(global_invocation_id) id: vec3<u32>) {
    let index = id.x;
    if index >= live_node_count(frame) {
        return;
    }
    check_masks[index] = check_node(index);
}

@compute @workgroup_size(1)
fn summarise_checks() {
    var counts: array<u32, CHECK_COUNTS_LEN>;
    let count = live_node_count(frame);
    for (var index = 0u; index < MAX_NODES; index++) {
        if index >= count {
            break;
        }
        let mask = check_masks[index];
        for (var bit = 0u; bit < CHECK_KIND_COUNT; bit++) {
            counts[bit] += (mask >> bit) & 1u;
        }
        counts[CHECK_KIND_COUNT] += select(0u, 1u, mask != 0u);
    }
    check_counts = counts;
}

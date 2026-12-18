// hit.wgsl: input events in, UI events out, in the same order. Targets in parallel, then one ordered fold.

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var<storage, read> nodes: array<Node>;
@group(0) @binding(4) var<storage, read> clips: array<vec4<i32>>;
@group(0) @binding(5) var<storage, read> node_status: array<u32>;
@group(0) @binding(3) var<storage, read> rects: array<vec4<i32>>;
@group(0) @binding(14) var<storage, read> inputs: array<InputEvent>;
@group(0) @binding(15) var<storage, read_write> hit_targets: array<u32>;
@group(0) @binding(16) var<storage, read_write> ui_events: array<UiEvent>;
@group(0) @binding(17) var<storage, read_write> hit_state: HitState;

fn accepts_pointer(index: u32) -> bool {
    let node = nodes[index];
    return node_status[index] == NODE_VALID && is_interactive_kind(node.kind) && !has_state(node, STATE_DISABLED);
}

fn topmost_target(x: i32, y: i32) -> u32 {
    let count = live_node_count(frame);
    for (var step = 0u; step < MAX_NODES; step++) {
        if step >= count {
            break;
        }
        let index = count - 1u - step;
        if accepts_pointer(index) && rect_contains_point(clips[index], x, y) {
            return index;
        }
    }
    return NO_NODE;
}

fn is_pointer_input(kind: u32) -> bool {
    return kind == INPUT_POINTER_DOWN || kind == INPUT_POINTER_MOVE || kind == INPUT_POINTER_UP;
}

@compute @workgroup_size(64)
fn find_targets(@builtin(global_invocation_id) id: vec3<u32>) {
    let index = id.x;
    if index >= live_input_count(frame) {
        return;
    }
    let input = inputs[index];
    var target_node = NO_NODE;
    if is_pointer_input(input.kind) {
        target_node = topmost_target(input.x, input.y);
    }
    hit_targets[index] = target_node;
}

fn ui_event(kind: u32, node: u32, value: u32, input_index: u32) -> UiEvent {
    return UiEvent(kind, node, value, input_index);
}

fn activation_value(index: u32, x: i32) -> u32 {
    let node = nodes[index];
    if node.kind == KIND_TOGGLE || node.kind == KIND_CHECKBOX {
        return select(1u, 0u, has_state(node, STATE_CHECKED));
    }
    if node.kind == KIND_SLIDER {
        return slider_value_at(rects[index], x);
    }
    return 0u;
}

fn pointer_down(state: ptr<function, HitState>, input: InputEvent, target_node: u32, input_index: u32) -> UiEvent {
    if target_node == NO_NODE {
        (*state).focused = NO_NODE;
        return ui_event(UI_NONE, NO_NODE, 0u, input_index);
    }
    (*state).captured = target_node;
    (*state).focused = target_node;
    let node = nodes[target_node];
    if node.kind == KIND_SLIDER {
        return ui_event(UI_DRAG_VALUE, target_node, slider_value_at(rects[target_node], input.x), input_index);
    }
    if node.kind == KIND_TEXT_FIELD {
        return ui_event(UI_FOCUS, target_node, caret_index_at(node, rects[target_node], input.x), input_index);
    }
    return ui_event(UI_PRESS, target_node, 0u, input_index);
}

fn pointer_move(state: ptr<function, HitState>, input: InputEvent, target_node: u32, input_index: u32) -> UiEvent {
    let captured = (*state).captured;
    if captured != NO_NODE {
        if nodes[captured].kind == KIND_SLIDER {
            return ui_event(UI_DRAG_VALUE, captured, slider_value_at(rects[captured], input.x), input_index);
        }
        return ui_event(UI_NONE, NO_NODE, 0u, input_index);
    }
    if target_node == (*state).hovered {
        return ui_event(UI_NONE, NO_NODE, 0u, input_index);
    }
    (*state).hovered = target_node;
    return ui_event(UI_HOVER, target_node, 0u, input_index);
}

fn pointer_up(state: ptr<function, HitState>, input: InputEvent, target_node: u32, input_index: u32) -> UiEvent {
    let captured = (*state).captured;
    if captured == NO_NODE {
        return ui_event(UI_NONE, NO_NODE, 0u, input_index);
    }
    (*state).captured = NO_NODE;
    if target_node != captured {
        return ui_event(UI_CANCEL, captured, 0u, input_index);
    }
    return ui_event(UI_ACTIVATE, captured, activation_value(captured, input.x), input_index);
}

fn key_press(state: ptr<function, HitState>, input: InputEvent, input_index: u32) -> UiEvent {
    if (*state).focused == NO_NODE {
        return ui_event(UI_NONE, NO_NODE, 0u, input_index);
    }
    return ui_event(UI_KEY, (*state).focused, input.key, input_index);
}

fn fold_one(state: ptr<function, HitState>, input_index: u32) -> UiEvent {
    let input = inputs[input_index];
    let target_node = hit_targets[input_index];
    switch input.kind {
        case INPUT_POINTER_DOWN: { return pointer_down(state, input, target_node, input_index); }
        case INPUT_POINTER_MOVE: { return pointer_move(state, input, target_node, input_index); }
        case INPUT_POINTER_UP: { return pointer_up(state, input, target_node, input_index); }
        case INPUT_KEY: { return key_press(state, input, input_index); }
        default: { return ui_event(UI_NONE, NO_NODE, 0u, input_index); }
    }
}

fn live_node_or_none(index: u32) -> u32 {
    return select(NO_NODE, index, index < live_node_count(frame));
}

fn sanitised_state(state: HitState) -> HitState {
    return HitState(live_node_or_none(state.captured), live_node_or_none(state.hovered),
                    live_node_or_none(state.focused), state.processed);
}

@compute @workgroup_size(1)
fn fold_events() {
    var state = sanitised_state(hit_state);
    let count = live_input_count(frame);
    for (var input_index = 0u; input_index < MAX_INPUT_EVENTS; input_index++) {
        if input_index >= count {
            break;
        }
        ui_events[input_index] = fold_one(&state, input_index);
    }
    state.processed = state.processed + count;
    hit_state = state;
}

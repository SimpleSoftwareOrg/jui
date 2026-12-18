// layout.wgsl: strictly top-down tile-grid layout; one invocation per node walks its own ancestor chain.

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var<storage, read> nodes: array<Node>;
@group(0) @binding(2) var<storage, read> track_lists: array<TrackList>;
@group(0) @binding(3) var<storage, read_write> rects: array<vec4<i32>>;
@group(0) @binding(4) var<storage, read_write> clips: array<vec4<i32>>;
@group(0) @binding(5) var<storage, read_write> node_status: array<u32>;

struct Chain {
    members: array<u32, MAX_DEPTH>,
    length: u32,
    status: u32,
}

struct TrackSpan {
    offset: i32,
    size: i32,
}

struct Placement {
    rect: vec4<i32>,
    clip: vec4<i32>,
    status: u32,
}

fn track_entry(list: u32, track: u32) -> u32 {
    if list == NO_TRACK_LIST {
        return TRACK_FR_FLAG | 1u;
    }
    return track_lists[list].tracks[track];
}

fn is_fr_track(entry: u32) -> bool {
    return (entry & TRACK_FR_FLAG) != 0u;
}

fn track_amount(entry: u32) -> u32 {
    return entry & TRACK_AMOUNT_MASK;
}

fn track_list_is_valid(list: u32, count: u32) -> bool {
    if list == NO_TRACK_LIST {
        return true;
    }
    if list >= MAX_TRACK_LISTS {
        return false;
    }
    for (var track = 0u; track < MAX_GRID_TRACKS; track++) {
        if track >= count {
            break;
        }
        let entry = track_entry(list, track);
        let amount = track_amount(entry);
        if is_fr_track(entry) && (amount == 0u || amount > MAX_FR_WEIGHT) {
            return false;
        }
        if !is_fr_track(entry) && amount > MAX_FIXED_TRACK_UNITS {
            return false;
        }
    }
    return true;
}

fn grid_is_valid(node: Node) -> bool {
    let columns_ok = node.grid_columns >= 1u && node.grid_columns <= MAX_GRID_TRACKS;
    let rows_ok = node.grid_rows >= 1u && node.grid_rows <= MAX_GRID_TRACKS;
    let tokens_ok = node.gap < SPACING_COUNT && node.padding < SPACING_COUNT;
    if !(columns_ok && rows_ok && tokens_ok) {
        return false;
    }
    return track_list_is_valid(node.column_tracks, node.grid_columns)
        && track_list_is_valid(node.row_tracks, node.grid_rows);
}

fn slot_is_valid(node: Node, parent: Node) -> bool {
    let columns_ok = node.column_span >= 1u && node.column < parent.grid_columns
        && node.column_span <= parent.grid_columns - node.column;
    let rows_ok = node.row_span >= 1u && node.row < parent.grid_rows
        && node.row_span <= parent.grid_rows - node.row;
    return columns_ok && rows_ok;
}

fn text_is_valid(node: Node) -> bool {
    let text_end = min(frame.text_bytes, MAX_TEXT_BYTES);
    return node.text_start <= text_end && node.text_length <= text_end - node.text_start;
}

fn own_status(index: u32) -> u32 {
    let node = nodes[index];
    var status = NODE_VALID;
    if node.kind >= KIND_COUNT {
        status |= NODE_BAD_KIND;
    }
    if !grid_is_valid(node) {
        status |= NODE_BAD_GRID;
    }
    if !text_is_valid(node) {
        status |= NODE_BAD_TEXT;
    }
    if index != ROOT_NODE && node.parent < index && !slot_is_valid(node, nodes[node.parent]) {
        status |= NODE_BAD_SLOT;
    }
    return status;
}

fn ancestor_chain(index: u32) -> Chain {
    var chain: Chain;
    chain.length = 0u;
    chain.status = NODE_TOO_DEEP;
    var current = index;
    for (var step = 0u; step < MAX_DEPTH; step++) {
        chain.members[step] = current;
        chain.length = step + 1u;
        if current == ROOT_NODE {
            chain.status = NODE_VALID;
            break;
        }
        let parent = nodes[current].parent;
        if parent >= current {
            chain.status = select(NODE_INVALID_ANCESTOR, NODE_BAD_ORDER, current == index);
            break;
        }
        current = parent;
    }
    return chain;
}

fn fr_weight_total(list: u32, count: u32) -> u32 {
    var total = 0u;
    for (var track = 0u; track < MAX_GRID_TRACKS; track++) {
        if track >= count {
            break;
        }
        let entry = track_entry(list, track);
        if is_fr_track(entry) {
            total += track_amount(entry);
        }
    }
    return total;
}

fn fixed_px_total(list: u32, count: u32) -> i32 {
    var total = 0;
    for (var track = 0u; track < MAX_GRID_TRACKS; track++) {
        if track >= count {
            break;
        }
        let entry = track_entry(list, track);
        if !is_fr_track(entry) {
            total += i32(track_amount(entry)) * TRACK_UNIT_PX;
        }
    }
    return total;
}

fn fr_floor_share(entry: u32, fr_space: i32, weight_total: u32) -> i32 {
    return fr_space * i32(track_amount(entry)) / i32(max(weight_total, 1u));
}

fn fr_leftover(list: u32, count: u32, fr_space: i32, weight_total: u32) -> i32 {
    var distributed = 0;
    for (var track = 0u; track < MAX_GRID_TRACKS; track++) {
        if track >= count {
            break;
        }
        let entry = track_entry(list, track);
        if is_fr_track(entry) {
            distributed += fr_floor_share(entry, fr_space, weight_total);
        }
    }
    return fr_space - distributed;
}

fn track_span(list: u32, count: u32, content: i32, gap: i32, first: u32, span: u32) -> TrackSpan {
    let available = max(content - gap * i32(count - 1u), 0);
    let weight_total = fr_weight_total(list, count);
    let fr_space = max(available - fixed_px_total(list, count), 0);
    let leftover = fr_leftover(list, count, fr_space, weight_total);
    var fr_rank = 0;
    var cursor = 0;
    var result = TrackSpan(0, 0);
    for (var track = 0u; track < MAX_GRID_TRACKS; track++) {
        if track >= first + span {
            break;
        }
        let entry = track_entry(list, track);
        var size = i32(track_amount(entry)) * TRACK_UNIT_PX;
        if is_fr_track(entry) {
            size = fr_floor_share(entry, fr_space, weight_total) + select(0, 1, fr_rank < leftover);
            fr_rank += 1;
        }
        if track == first {
            result.offset = cursor;
        }
        if track >= first {
            result.size += size + select(0, gap, track > first);
        }
        cursor += size + gap;
    }
    return result;
}

fn child_rect(parent: Node, parent_rect: vec4<i32>, child: Node) -> vec4<i32> {
    let padding = spacing_px(parent.padding);
    let gap = spacing_px(parent.gap);
    let content = inset_rect(parent_rect, padding, padding);
    let columns = track_span(parent.column_tracks, parent.grid_columns, rect_width(content), gap,
                             child.column, child.column_span);
    let rows = track_span(parent.row_tracks, parent.grid_rows, rect_height(content), gap,
                          child.row, child.row_span);
    let x = content.x + columns.offset;
    let y = content.y + rows.offset;
    return vec4<i32>(x, y, x + columns.size, y + rows.size);
}

fn invalid_placement(status: u32) -> Placement {
    return Placement(empty_rect(), empty_rect(), status);
}

fn place_node(index: u32) -> Placement {
    let chain = ancestor_chain(index);
    if chain.status != NODE_VALID {
        return invalid_placement(chain.status);
    }
    var rect = viewport_rect(frame);
    var clip = rect;
    for (var level = 0u; level < MAX_DEPTH; level++) {
        if level >= chain.length {
            break;
        }
        let member = chain.members[chain.length - 1u - level];
        let status = own_status(member);
        if status != NODE_VALID {
            return invalid_placement(select(NODE_INVALID_ANCESTOR, status, member == index));
        }
        if member != ROOT_NODE {
            let parent = nodes[member].parent;
            rect = child_rect(nodes[parent], rect, nodes[member]);
            clip = intersect_rects(clip, rect);
        }
    }
    return Placement(rect, clip, NODE_VALID);
}

@compute @workgroup_size(64)
fn layout_nodes(@builtin(global_invocation_id) id: vec3<u32>) {
    let index = id.x;
    if index >= live_node_count(frame) {
        return;
    }
    let placement = place_node(index);
    rects[index] = placement.rect;
    clips[index] = placement.clip;
    node_status[index] = placement.status;
}

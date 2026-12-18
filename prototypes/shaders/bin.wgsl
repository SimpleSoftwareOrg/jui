// bin.wgsl: one invocation per 16x16 tile collects, in paint order, the primitives that touch it.

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(6) var<storage, read> prims: array<Prim>;
@group(0) @binding(7) var<storage, read_write> tile_counts: array<u32>;
@group(0) @binding(8) var<storage, read_write> tile_overflow: array<u32>;
@group(0) @binding(9) var<storage, read_write> tile_entries: array<u32>;
@group(0) @binding(10) var<storage, read_write> bin_summary: BinSummary;

fn tile_rect(tile: u32) -> vec4<i32> {
    let column = tile % tile_columns(frame);
    let row = tile / tile_columns(frame);
    let x = i32(column * TILE_SIZE_PX);
    let y = i32(row * TILE_SIZE_PX);
    return vec4<i32>(x, y, x + i32(TILE_SIZE_PX), y + i32(TILE_SIZE_PX));
}

fn prim_touches(prim: Prim, area: vec4<i32>) -> bool {
    if prim.kind == PRIM_NONE {
        return false;
    }
    return rects_overlap(intersect_rects(prim.bounds, prim.clip), area);
}

fn tile_count() -> u32 {
    return min(tile_columns(frame) * tile_rows(frame), MAX_TILES);
}

@compute @workgroup_size(64)
fn bin_tiles(@builtin(global_invocation_id) id: vec3<u32>) {
    let tile = id.x;
    if tile >= tile_count() {
        return;
    }
    let area = tile_rect(tile);
    let prim_count = live_node_count(frame) * PRIMS_PER_NODE;
    let first_entry = tile * TILE_LIST_CAP;
    var count = 0u;
    var overflow = 0u;
    for (var prim = 0u; prim < MAX_PRIMS; prim++) {
        if prim >= prim_count {
            break;
        }
        if !prim_touches(prims[prim], area) {
            continue;
        }
        if count == TILE_LIST_CAP {
            overflow = 1u;
            break;
        }
        tile_entries[first_entry + count] = prim;
        count += 1u;
    }
    for (var slot = count; slot < TILE_LIST_CAP; slot++) {
        tile_entries[first_entry + slot] = NO_PRIM;
    }
    tile_counts[tile] = count;
    tile_overflow[tile] = overflow;
}

@compute @workgroup_size(1)
fn summarise_bins() {
    var summary = BinSummary(0u, 0u, 0u, tile_count());
    for (var tile = 0u; tile < MAX_TILES; tile++) {
        if tile >= summary.tile_count {
            break;
        }
        summary.overflowed_tiles += tile_overflow[tile];
        summary.longest_list = max(summary.longest_list, tile_counts[tile]);
        summary.total_entries += tile_counts[tile];
    }
    bin_summary = summary;
}

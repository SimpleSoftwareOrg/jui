// raster.wgsl: full-screen triangle; each pixel walks its tile list and blends analytic SDF coverage "over".

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(6) var<storage, read> prims: array<Prim>;
@group(0) @binding(7) var<storage, read> tile_counts: array<u32>;
@group(0) @binding(8) var<storage, read> tile_overflow: array<u32>;
@group(0) @binding(9) var<storage, read> tile_entries: array<u32>;
@group(0) @binding(11) var<storage, read> text_words: array<u32>;

const ICON_SEGMENTS = array<vec4<f32>, 8>(
    vec4<f32>(0.22, 0.52, 0.42, 0.72), vec4<f32>(0.42, 0.72, 0.78, 0.30),
    vec4<f32>(0.38, 0.22, 0.62, 0.50), vec4<f32>(0.62, 0.50, 0.38, 0.78),
    vec4<f32>(0.25, 0.25, 0.75, 0.75), vec4<f32>(0.75, 0.25, 0.25, 0.75),
    vec4<f32>(0.50, 0.20, 0.50, 0.80), vec4<f32>(0.20, 0.50, 0.80, 0.50)
);
const ICON_SEGMENTS_PER_ICON: u32 = 2u;
const ICON_DOT_RADIUS: f32 = 0.25;
const HATCH_STRENGTH: f32 = 0.6;
const DIAGNOSTIC_STRENGTH: f32 = 1.0;

@vertex
fn fullscreen_vertex(@builtin(vertex_index) vertex: u32) -> @builtin(position) vec4<f32> {
    let corner = vec2<f32>(f32((vertex << 1u) & 2u), f32(vertex & 2u));
    return vec4<f32>(corner * 2.0 - 1.0, 0.0, 1.0);
}

fn unpack_rgb(rgb: u32) -> vec3<f32> {
    return vec3<f32>(f32((rgb >> 16u) & 0xffu), f32((rgb >> 8u) & 0xffu), f32(rgb & 0xffu)) / 255.0;
}

fn palette_colour(colour: u32) -> vec3<f32> {
    if is_palette_colour(colour) {
        return unpack_rgb(PALETTE_RGB[colour]);
    }
    return unpack_rgb(COLOUR_DIAGNOSTIC_RGB);
}

fn coverage_of(distance: f32) -> f32 {
    return clamp(0.5 - distance, 0.0, 1.0);
}

fn rounded_box_distance(point: vec2<f32>, bounds: vec4<i32>, radius: u32) -> f32 {
    let low = vec2<f32>(bounds.xy);
    let high = vec2<f32>(bounds.zw);
    let centre = (low + high) * 0.5;
    let half_size = (high - low) * 0.5;
    let corner = f32(radius);
    let offset = abs(point - centre) - half_size + corner;
    return length(max(offset, vec2<f32>(0.0))) + min(max(offset.x, offset.y), 0.0) - corner;
}

fn box_coverage(prim: Prim, point: vec2<f32>) -> f32 {
    return coverage_of(rounded_box_distance(point, prim.bounds, prim.radius));
}

fn border_coverage(prim: Prim, point: vec2<f32>) -> f32 {
    let distance = rounded_box_distance(point, prim.bounds, prim.radius);
    return coverage_of(distance) - coverage_of(distance + f32(prim.stroke));
}

fn segment_distance(point: vec2<f32>, start: vec2<f32>, end: vec2<f32>) -> f32 {
    let along = end - start;
    let fraction = clamp(dot(point - start, along) / max(dot(along, along), 1e-6), 0.0, 1.0);
    return length(point - start - along * fraction);
}

fn icon_coverage(prim: Prim, point: vec2<f32>) -> f32 {
    let origin = vec2<f32>(prim.bounds.xy);
    let size = vec2<f32>(prim.bounds.zw - prim.bounds.xy);
    let half_stroke = f32(prim.stroke) * 0.5;
    if prim.icon == ICON_DOT {
        let centre = origin + size * 0.5;
        return coverage_of(length(point - centre) - min(size.x, size.y) * ICON_DOT_RADIUS);
    }
    if prim.icon >= ICON_COUNT {
        return DIAGNOSTIC_STRENGTH;
    }
    var nearest = 1e9;
    for (var segment = 0u; segment < ICON_SEGMENTS_PER_ICON; segment++) {
        let line = ICON_SEGMENTS[prim.icon * ICON_SEGMENTS_PER_ICON + segment];
        nearest = min(nearest, segment_distance(point, origin + line.xy * size, origin + line.zw * size));
    }
    return coverage_of(nearest - half_stroke);
}

fn text_byte(offset: u32) -> u32 {
    return (text_words[offset / 4u] >> ((offset % 4u) * 8u)) & 0xffu;
}

fn glyph_of(character: u32) -> u32 {
    if character < FIRST_PRINTABLE_CHAR || character > LAST_PRINTABLE_CHAR {
        return REPLACEMENT_CHAR - FONT_ATLAS_FIRST_CHAR;
    }
    return character - FONT_ATLAS_FIRST_CHAR;
}

fn atlas_level(glyph: u32, x: i32, y: i32) -> f32 {
    if x < 0 || y < 0 || x >= i32(FONT_ATLAS_CELL_WIDTH) || y >= i32(FONT_ATLAS_CELL_HEIGHT) {
        return 0.0;
    }
    let pixel = glyph * FONT_ATLAS_CELL_WIDTH * FONT_ATLAS_CELL_HEIGHT + u32(y) * FONT_ATLAS_CELL_WIDTH + u32(x);
    let level = (FONT_ATLAS[pixel / 8u] >> ((pixel % 8u) * 4u)) & 0xfu;
    return f32(level) / f32(FONT_ATLAS_LEVELS);
}

fn glyph_sample(glyph: u32, position: vec2<f32>) -> f32 {
    let base = floor(position);
    let blend = position - base;
    let x = i32(base.x);
    let y = i32(base.y);
    let top = mix(atlas_level(glyph, x, y), atlas_level(glyph, x + 1, y), blend.x);
    let bottom = mix(atlas_level(glyph, x, y + 1), atlas_level(glyph, x + 1, y + 1), blend.x);
    return mix(top, bottom, blend.y);
}

fn text_coverage(prim: Prim, point: vec2<f32>) -> f32 {
    let scale = f32(max(prim.text_scale, 1u));
    let local = (point - vec2<f32>(prim.bounds.xy)) / scale;
    let advance = f32(FONT_ADVANCE_PX);
    let character_index = i32(floor(local.x / advance));
    if character_index < 0 || character_index >= i32(prim.text_length) || local.y < 0.0 {
        return 0.0;
    }
    let glyph = glyph_of(text_byte(prim.text_start + u32(character_index)));
    let within = vec2<f32>(local.x - f32(character_index) * advance, local.y);
    return glyph_sample(glyph, within - 0.5);
}

fn prim_coverage(prim: Prim, point: vec2<f32>) -> f32 {
    switch prim.kind {
        case PRIM_BOX: { return box_coverage(prim, point); }
        case PRIM_BORDER: { return border_coverage(prim, point); }
        case PRIM_TEXT: { return text_coverage(prim, point); }
        case PRIM_ICON: { return icon_coverage(prim, point); }
        default: { return 0.0; }
    }
}

fn is_hatch_pixel(pixel: vec2<u32>) -> bool {
    return ((pixel.x + pixel.y) / HATCH_PERIOD_PX) % 2u == 0u;
}

@fragment
fn shade_pixel(@builtin(position) position: vec4<f32>) -> @location(0) vec4<f32> {
    let pixel = vec2<u32>(position.xy);
    let tile = (pixel.y / TILE_SIZE_PX) * tile_columns(frame) + pixel.x / TILE_SIZE_PX;
    let point = position.xy;
    var colour = palette_colour(COLOUR_PAGE);
    let count = min(tile_counts[tile], TILE_LIST_CAP);
    for (var entry = 0u; entry < TILE_LIST_CAP; entry++) {
        if entry >= count {
            break;
        }
        let prim = prims[tile_entries[tile * TILE_LIST_CAP + entry]];
        if !rect_contains_point(prim.clip, i32(pixel.x), i32(pixel.y)) {
            continue;
        }
        colour = mix(colour, palette_colour(prim.colour), prim_coverage(prim, point));
    }
    if tile_overflow[tile] != 0u && is_hatch_pixel(pixel) {
        colour = mix(colour, unpack_rgb(COLOUR_DIAGNOSTIC_RGB), HATCH_STRENGTH);
    }
    return vec4<f32>(colour, 1.0);
}

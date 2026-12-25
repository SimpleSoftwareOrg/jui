struct Viewport {
    size: vec2<f32>,
    inverse_size: vec2<f32>,
}

struct Instance {
    @location(0) rect: vec4<f32>,
    @location(1) radii: vec4<f32>,
    @location(2) params: vec4<f32>,
    @location(3) extra: vec4<f32>,
    @location(4) clip: vec4<f32>,
    @location(5) fill: vec4<f32>,
    @location(6) edge: vec4<f32>,
}

struct Varyings {
    @builtin(position) position: vec4<f32>,
    @location(0) @interpolate(flat) rect: vec4<f32>,
    @location(1) @interpolate(flat) radii: vec4<f32>,
    @location(2) @interpolate(flat) params: vec4<f32>,
    @location(3) @interpolate(flat) extra: vec4<f32>,
    @location(4) @interpolate(flat) clip: vec4<f32>,
    @location(5) @interpolate(flat) fill: vec4<f32>,
    @location(6) @interpolate(flat) edge: vec4<f32>,
}

@group(0) @binding(0) var<uniform> viewport: Viewport;
@group(0) @binding(1) var glyph_atlas: texture_2d<f32>;
@group(0) @binding(2) var glyph_sampler: sampler;

const KIND_SHADOW: f32 = 1.0;
const KIND_GLYPH: f32 = 2.0;
const KIND_IMAGE: f32 = 3.0;
const KIND_SEGMENT: f32 = 4.0;
const KIND_TRAPEZOID: f32 = 5.0;
const KIND_ARC: f32 = 6.0;
const KIND_HALF: f32 = 0.5;
const CAP_ROUND: u32 = 1u;
const CAP_SQUARE: u32 = 2u;
const JOIN_MITER: u32 = 0u;
const JOIN_ROUND: u32 = 1u;
const START_JOINT: u32 = 16u;
const END_JOINT: u32 = 32u;
const LEFT_SIDE: u32 = 1u;
const RIGHT_SIDE: u32 = 2u;
const PART_REFLEX: u32 = 1u;
const PART_WHOLE: u32 = 2u;
const MITER_LIMIT: f32 = 4.0;

@vertex
fn quad_vertex(@builtin(vertex_index) corner_index: u32, instance: Instance) -> Varyings {
    let corner = vec2<f32>(f32(corner_index & 1u), f32(corner_index >> 1u));
    let grow = select(0.0, 1.0, instance.params.x < KIND_SHADOW - KIND_HALF);
    let pixel = instance.rect.xy - vec2<f32>(grow, grow) + corner * (instance.rect.zw + vec2<f32>(2.0 * grow, 2.0 * grow));
    let clip_space = vec2<f32>(pixel.x * viewport.inverse_size.x * 2.0 - 1.0, 1.0 - pixel.y * viewport.inverse_size.y * 2.0);
    var out: Varyings;
    out.position = vec4<f32>(clip_space, 0.0, 1.0);
    out.rect = instance.rect;
    out.radii = instance.radii;
    out.params = instance.params;
    out.extra = instance.extra;
    out.clip = instance.clip;
    out.fill = instance.fill;
    out.edge = instance.edge;
    return out;
}

fn rounded_rect_distance(local: vec2<f32>, half_size: vec2<f32>, radii: vec4<f32>) -> f32 {
    let radius = select(select(radii.x, radii.w, local.y >= 0.0), select(radii.y, radii.z, local.y >= 0.0), local.x >= 0.0);
    let offset = abs(local) - half_size + vec2<f32>(radius, radius);
    return min(max(offset.x, offset.y), 0.0) + length(max(offset, vec2<f32>(0.0, 0.0))) - radius;
}

fn coverage(distance: f32) -> f32 {
    return clamp(0.5 - distance, 0.0, 1.0);
}

fn median_of_three(colour: vec3<f32>) -> f32 {
    return max(min(colour.r, colour.g), min(max(colour.r, colour.g), colour.b));
}

fn error_function(value: f32) -> f32 {
    let magnitude = abs(value);
    let ratio = 1.0 / (1.0 + 0.3275911 * magnitude);
    let series = ((((1.061405429 * ratio - 1.453152027) * ratio + 1.421413741) * ratio - 0.284496736) * ratio + 0.254829592) * ratio;
    return sign(value) * (1.0 - series * exp(-magnitude * magnitude));
}

fn gauss_span(low: f32, high: f32, sigma: f32) -> f32 {
    let scale = 1.0 / (sigma * 1.4142135623730951);
    return 0.5 * (error_function(high * scale) - error_function(low * scale));
}

fn rounded_half_width(offset_y: f32, half_size: vec2<f32>, corner: f32) -> f32 {
    let radius = min(corner, min(half_size.x, half_size.y));
    let into_corner = abs(offset_y) - (half_size.y - radius);
    if into_corner <= 0.0 {
        return half_size.x;
    }
    if into_corner >= radius {
        return 0.0;
    }
    return half_size.x - radius + sqrt(max(radius * radius - into_corner * into_corner, 0.0));
}

fn shadow_sample(delta: vec2<f32>, half_size: vec2<f32>, corner: f32, sigma: f32, sample_y: f32) -> f32 {
    let half_width = rounded_half_width(sample_y, half_size, corner);
    if half_width <= 0.0 {
        return 0.0;
    }
    let span = gauss_span(-half_width - delta.x, half_width - delta.x, sigma);
    let normalised = (delta.y - sample_y) / sigma;
    return span * exp(-0.5 * normalised * normalised) / (sigma * 2.5066282746310002);
}

fn shadow_coverage(delta: vec2<f32>, half_size: vec2<f32>, corner: f32, sigma: f32) -> f32 {
    let low = max(-half_size.y, delta.y - 3.0 * sigma);
    let high = min(half_size.y, delta.y + 3.0 * sigma);
    if high <= low {
        return 0.0;
    }
    let middle = (low + high) * 0.5;
    let extent = (high - low) * 0.5;
    let centre = shadow_sample(delta, half_size, corner, sigma, middle);
    let inner = shadow_sample(delta, half_size, corner, sigma, middle - 0.405845151 * extent)
        + shadow_sample(delta, half_size, corner, sigma, middle + 0.405845151 * extent);
    let between = shadow_sample(delta, half_size, corner, sigma, middle - 0.741531186 * extent)
        + shadow_sample(delta, half_size, corner, sigma, middle + 0.741531186 * extent);
    let outer = shadow_sample(delta, half_size, corner, sigma, middle - 0.949107912 * extent)
        + shadow_sample(delta, half_size, corner, sigma, middle + 0.949107912 * extent);
    let total = centre * 0.417959184 + inner * 0.381830051 + between * 0.279705391 + outer * 0.129484966;
    return clamp(total * extent, 0.0, 1.0);
}

fn premultiply(colour: vec4<f32>) -> vec4<f32> {
    return vec4<f32>(colour.rgb * colour.a, colour.a);
}

fn box_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let half_size = in.rect.zw * 0.5;
    let box_distance = rounded_rect_distance(pixel - in.rect.xy - half_size, half_size, in.radii);
    let circle = length(pixel - in.extra.xy) - in.extra.z;
    let distance = select(box_distance, max(box_distance, circle), in.extra.z > 0.0);
    let inner = coverage(distance + in.params.y);
    return mix(premultiply(in.edge), premultiply(in.fill), inner) * coverage(distance);
}

fn shadow_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let half_size = in.extra.zw * 0.5;
    let delta = pixel - in.extra.xy - half_size;
    return premultiply(in.fill) * shadow_coverage(delta, half_size, in.radii.x, in.params.z);
}

fn texture_point(pixel: vec2<f32>, in: Varyings) -> vec2<f32> {
    let fraction = (pixel - in.rect.xy) / in.rect.zw;
    return mix(in.extra.xy, in.extra.zw, fraction);
}

fn image_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let half_size = in.rect.zw * 0.5;
    let distance = rounded_rect_distance(pixel - in.rect.xy - half_size, half_size, in.radii);
    let texel = textureSampleLevel(glyph_atlas, glyph_sampler, texture_point(pixel, in), 0.0);
    return texel * (in.fill.a * coverage(distance));
}

fn glyph_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let texel = textureSampleLevel(glyph_atlas, glyph_sampler, texture_point(pixel, in), 0.0);
    let distance = median_of_three(texel.rgb);
    return premultiply(in.fill) * clamp((distance - 0.5) * in.params.z + 0.5, 0.0, 1.0);
}

fn code_of(value: f32) -> u32 {
    return u32(floor(value + 0.5));
}

fn diamond_direction(diamond: f32) -> vec2<f32> {
    if diamond < 1.0 {
        return vec2<f32>(1.0 - diamond, diamond);
    }
    if diamond < 2.0 {
        return vec2<f32>(1.0 - diamond, 2.0 - diamond);
    }
    if diamond < 3.0 {
        return vec2<f32>(diamond - 3.0, 2.0 - diamond);
    }
    return vec2<f32>(diamond - 3.0, diamond - 4.0);
}

fn unit_direction(diamond: f32) -> vec2<f32> {
    let direction = diamond_direction(diamond);
    let size = sqrt(direction.x * direction.x + direction.y * direction.y);
    return direction / size;
}

fn length_of(across: f32, down: f32) -> f32 {
    return sqrt(across * across + down * down);
}

fn cap_distance(beyond: f32, offset: f32, half_width: f32, cap: u32) -> f32 {
    if cap == CAP_ROUND {
        return length_of(max(beyond, 0.0), offset) - half_width;
    }
    return select(beyond, beyond - half_width, cap == CAP_SQUARE);
}

fn join_distance(relative: vec2<f32>, direction: vec2<f32>, plane: vec2<f32>, half_width: f32, join: u32) -> f32 {
    if join == JOIN_ROUND {
        return length_of(relative.x, relative.y) - half_width;
    }
    let normal = vec2<f32>(-direction.y, direction.x);
    let mitre = vec2<f32>(-plane.y, plane.x);
    let cosine = abs(direction.x * plane.x + direction.y * plane.y);
    let strip = abs(relative.x * normal.x + relative.y * normal.y) - half_width;
    if join == JOIN_MITER && cosine * MITER_LIMIT >= 1.0 {
        return strip;
    }
    return max(strip, abs(relative.x * mitre.x + relative.y * mitre.y) - half_width * cosine);
}

fn dash_distance(in: Varyings, along: f32, offset: f32, cap: u32) -> f32 {
    let dash = in.radii.z;
    let period = dash + in.radii.w;
    let place = along - period * floor(along / period);
    let outside = select(min(place - dash, period - place), -min(place, dash - place), place < dash);
    return cap_distance(outside, offset, in.params.y, cap);
}

fn segment_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let start = in.extra.xy;
    let end = in.extra.zw;
    let length = max(length_of(end.x - start.x, end.y - start.y), 1e-6);
    let direction = vec2<f32>((end.x - start.x) / length, (end.y - start.y) / length);
    let from_start = pixel - start;
    let from_end = pixel - end;
    let along = from_start.x * direction.x + from_start.y * direction.y;
    let offset = from_start.x * -direction.y + from_start.y * direction.x;
    let half_width = in.params.y;
    let code = code_of(in.params.z);
    let cap = code & 3u;
    let join = (code >> 2u) & 3u;
    var distance = abs(offset) - half_width;
    if (code & START_JOINT) == 0u {
        distance = max(distance, cap_distance(-along, offset, half_width, cap));
    } else {
        let plane = unit_direction(in.radii.x);
        if from_start.x * plane.x + from_start.y * plane.y < 0.0 {
            return vec4<f32>(0.0, 0.0, 0.0, 0.0);
        }
        distance = select(distance, join_distance(from_start, direction, plane, half_width, join), along < 0.0);
    }
    if (code & END_JOINT) == 0u {
        distance = max(distance, cap_distance(along - length, offset, half_width, cap));
    } else {
        let plane = unit_direction(in.radii.y);
        if from_end.x * plane.x + from_end.y * plane.y >= 0.0 {
            return vec4<f32>(0.0, 0.0, 0.0, 0.0);
        }
        distance = select(distance, join_distance(from_end, direction, plane, half_width, join), along > length);
    }
    if in.radii.z > 0.0 {
        distance = max(distance, dash_distance(in, in.params.w + along, offset, cap));
    }
    return premultiply(in.fill) * coverage(distance);
}

fn gradient_weight(pixel: vec2<f32>, in: Varyings) -> f32 {
    let span = in.radii.zw - in.radii.xy;
    let relative = pixel - in.radii.xy;
    let extent = span.x * span.x + span.y * span.y;
    return select(0.0, clamp((relative.x * span.x + relative.y * span.y) / extent, 0.0, 1.0), extent > 0.0);
}

fn trapezoid_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let sides = code_of(in.params.w);
    let left = in.params.y;
    let right = in.params.z;
    if ((sides & LEFT_SIDE) == 0u && pixel.x < left) || ((sides & RIGHT_SIDE) == 0u && pixel.x >= right) {
        return vec4<f32>(0.0, 0.0, 0.0, 0.0);
    }
    let width = right - left;
    let fraction = (pixel.x - left) / width;
    let top = in.extra.x * (1.0 - fraction) + in.extra.y * fraction;
    let bottom = in.extra.z * (1.0 - fraction) + in.extra.w * fraction;
    let above = (top - pixel.y) / length_of(1.0, (in.extra.y - in.extra.x) / width);
    let below = (pixel.y - bottom) / length_of(1.0, (in.extra.w - in.extra.z) / width);
    var distance = max(above, below);
    distance = select(distance, max(distance, left - pixel.x), (sides & LEFT_SIDE) != 0u);
    distance = select(distance, max(distance, pixel.x - right), (sides & RIGHT_SIDE) != 0u);
    let weight = gradient_weight(pixel, in);
    let colour = in.fill * (1.0 - weight) + in.edge * weight;
    return premultiply(colour) * coverage(distance);
}

fn arc_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    let relative = pixel - in.extra.xy;
    let radius = length_of(relative.x, relative.y);
    var distance = radius - in.extra.z;
    distance = select(distance, max(distance, in.extra.w - radius), in.extra.w > 0.0);
    let part = code_of(in.radii.z);
    if part != PART_WHOLE {
        let first = unit_direction(in.radii.x);
        let last = unit_direction(in.radii.y);
        let from_start = -(first.x * relative.y - first.y * relative.x);
        let to_end = last.x * relative.y - last.y * relative.x;
        distance = max(distance, select(max(from_start, to_end), min(from_start, to_end), part == PART_REFLEX));
    }
    return premultiply(in.fill) * coverage(distance);
}

fn shape_colour(pixel: vec2<f32>, in: Varyings) -> vec4<f32> {
    if in.params.x > KIND_ARC - KIND_HALF {
        return arc_colour(pixel, in);
    }
    if in.params.x > KIND_TRAPEZOID - KIND_HALF {
        return trapezoid_colour(pixel, in);
    }
    return segment_colour(pixel, in);
}

@fragment
fn quad_fragment(in: Varyings) -> @location(0) vec4<f32> {
    let pixel = in.position.xy;
    let inside = pixel.x >= in.clip.x && pixel.y >= in.clip.y && pixel.x < in.clip.z && pixel.y < in.clip.w;
    var colour: vec4<f32>;
    if in.params.x > KIND_SEGMENT - KIND_HALF {
        colour = shape_colour(pixel, in);
    } else if in.params.x > KIND_IMAGE - KIND_HALF {
        colour = image_colour(pixel, in);
    } else if in.params.x > KIND_GLYPH - KIND_HALF {
        colour = glyph_colour(pixel, in);
    } else if in.params.x > KIND_SHADOW - KIND_HALF {
        colour = shadow_colour(pixel, in);
    } else {
        colour = box_colour(pixel, in);
    }
    return select(vec4<f32>(0.0, 0.0, 0.0, 0.0), colour, inside);
}

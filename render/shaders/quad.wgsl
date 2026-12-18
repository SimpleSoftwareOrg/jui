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
const KIND_HALF: f32 = 0.5;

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
    let distance = rounded_rect_distance(pixel - in.rect.xy - half_size, half_size, in.radii);
    let inner = coverage(distance + in.params.y);
    return premultiply(mix(in.edge, in.fill, inner)) * coverage(distance);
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

@fragment
fn quad_fragment(in: Varyings) -> @location(0) vec4<f32> {
    let pixel = in.position.xy;
    let inside = pixel.x >= in.clip.x && pixel.y >= in.clip.y && pixel.x < in.clip.z && pixel.y < in.clip.w;
    var colour: vec4<f32>;
    if in.params.x > KIND_IMAGE - KIND_HALF {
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

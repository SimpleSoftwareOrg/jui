struct Viewport {
    size: vec2<f32>,
    inverse_size: vec2<f32>,
}

struct Instance {
    @location(0) rect: vec4<f32>,
    @location(1) fill: vec4<f32>,
    @location(2) edge: vec4<f32>,
    @location(3) shape: vec4<f32>,
    @location(4) atlas_rect: vec4<f32>,
}

struct Varyings {
    @builtin(position) position: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) @interpolate(flat) half_size: vec2<f32>,
    @location(3) @interpolate(flat) fill: vec4<f32>,
    @location(4) @interpolate(flat) edge: vec4<f32>,
    @location(5) @interpolate(flat) shape: vec4<f32>,
}

@group(0) @binding(0) var<uniform> viewport: Viewport;
@group(0) @binding(1) var glyph_atlas: texture_2d<f32>;
@group(0) @binding(2) var glyph_sampler: sampler;
@group(0) @binding(3) var msdf_atlas: texture_2d<f32>;

const GLYPH_THRESHOLD: f32 = 0.5;
const MSDF_THRESHOLD: f32 = 1.5;

@vertex
fn quad_vertex(@builtin(vertex_index) corner_index: u32, instance: Instance) -> Varyings {
    let corner = vec2<f32>(f32(corner_index & 1u), f32(corner_index >> 1u));
    let pixel = instance.rect.xy + corner * instance.rect.zw;
    let clip = vec2<f32>(pixel.x * viewport.inverse_size.x * 2.0 - 1.0, 1.0 - pixel.y * viewport.inverse_size.y * 2.0);
    var out: Varyings;
    out.position = vec4<f32>(clip, 0.0, 1.0);
    out.local = pixel - instance.rect.xy - instance.rect.zw * 0.5;
    out.uv = mix(instance.atlas_rect.xy, instance.atlas_rect.zw, corner);
    out.half_size = instance.rect.zw * 0.5;
    out.fill = instance.fill;
    out.edge = instance.edge;
    out.shape = instance.shape;
    return out;
}

fn coverage_of(distance: f32) -> f32 {
    return clamp(0.5 - distance, 0.0, 1.0);
}

fn rounded_box_distance(local: vec2<f32>, half_size: vec2<f32>, radius: f32) -> f32 {
    let offset = abs(local) - half_size + radius;
    return length(max(offset, vec2<f32>(0.0))) + min(max(offset.x, offset.y), 0.0) - radius;
}

fn median_of_three(colour: vec3<f32>) -> f32 {
    return max(min(colour.r, colour.g), min(max(colour.r, colour.g), colour.b));
}

fn msdf_coverage(uv: vec2<f32>, screen_range: f32) -> f32 {
    let distance = median_of_three(textureSampleLevel(msdf_atlas, glyph_sampler, uv, 0.0).rgb);
    return clamp((distance - 0.5) * screen_range + 0.5, 0.0, 1.0);
}

fn premultiply(colour: vec4<f32>) -> vec4<f32> {
    return vec4<f32>(colour.rgb * colour.a, colour.a);
}

@fragment
fn quad_fragment(in: Varyings) -> @location(0) vec4<f32> {
    let distance = rounded_box_distance(in.local, in.half_size, in.shape.x);
    let outer = coverage_of(distance);
    let inner = coverage_of(distance + in.shape.y);
    let box_colour = premultiply(mix(in.edge, in.fill, inner)) * outer;
    let glyph_coverage = textureSampleLevel(glyph_atlas, glyph_sampler, in.uv, 0.0).r;
    let field_coverage = msdf_coverage(in.uv, in.shape.w);
    let coverage = select(glyph_coverage, field_coverage, in.shape.z > MSDF_THRESHOLD);
    let glyph_colour = premultiply(in.fill) * coverage;
    return select(box_colour, glyph_colour, in.shape.z > GLYPH_THRESHOLD);
}

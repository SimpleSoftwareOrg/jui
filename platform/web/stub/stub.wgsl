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
    @location(5) @interpolate(flat) fill: vec4<f32>,
    @location(6) @interpolate(flat) edge: vec4<f32>,
}

@group(0) @binding(0) var<uniform> viewport: Viewport;
@group(0) @binding(1) var glyph_atlas: texture_2d<f32>;
@group(0) @binding(2) var glyph_sampler: sampler;

@vertex
fn quad_vertex(@builtin(vertex_index) corner_index: u32, instance: Instance) -> Varyings {
    let corner = vec2<f32>(f32(corner_index & 1u), f32(corner_index >> 1u));
    let pixel = instance.rect.xy + corner * instance.rect.zw;
    let clip_space = vec2<f32>(pixel.x * viewport.inverse_size.x * 2.0 - 1.0, 1.0 - pixel.y * viewport.inverse_size.y * 2.0);
    return Varyings(vec4<f32>(clip_space, 0.0, 1.0), instance.rect, instance.radii, instance.params, instance.fill, instance.edge);
}

fn rounded_rect_distance(local: vec2<f32>, half_size: vec2<f32>, radius: f32) -> f32 {
    let inner = abs(local) - half_size + vec2<f32>(radius, radius);
    return length(max(inner, vec2<f32>(0.0, 0.0))) + min(max(inner.x, inner.y), 0.0) - radius;
}

@fragment
fn quad_fragment(in: Varyings) -> @location(0) vec4<f32> {
    let half_size = in.rect.zw * 0.5;
    let local = in.position.xy - in.rect.xy - half_size;
    let distance = rounded_rect_distance(local, half_size, in.radii.x);
    let coverage = clamp(0.5 - distance, 0.0, 1.0);
    let inner = clamp(0.5 - distance - in.params.y, 0.0, 1.0);
    let colour = mix(in.edge, in.fill, inner);
    let unused = textureSampleLevel(glyph_atlas, glyph_sampler, vec2<f32>(0.0, 0.0), 0.0).r * 0.0;
    return vec4<f32>(colour.rgb * colour.a, colour.a) * (coverage + unused);
}

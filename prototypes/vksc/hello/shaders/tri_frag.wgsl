@fragment
fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {
    let checker = (floor(uv.x * 8.0) + floor(uv.y * 8.0)) % 2.0;
    return vec4<f32>(uv.x, uv.y, 0.25 + 0.5 * checker, 1.0);
}

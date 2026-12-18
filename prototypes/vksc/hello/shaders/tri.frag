#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
void main() {
    float checker = mod(floor(uv.x * 8.0) + floor(uv.y * 8.0), 2.0);
    color = vec4(uv.x, uv.y, 0.25 + 0.5 * checker, 1.0);
}

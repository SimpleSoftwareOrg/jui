#version 300 es

precision highp float;
precision highp int;

struct Viewport {
    vec2 size;
    vec2 inverse_size;
};
struct Instance {
    vec4 rect;
    vec4 radii;
    vec4 params;
    vec4 extra;
    vec4 clip;
    vec4 fill;
    vec4 edge;
};
struct Varyings {
    vec4 position;
    vec4 rect;
    vec4 radii;
    vec4 params;
    vec4 extra;
    vec4 clip;
    vec4 fill;
    vec4 edge;
};
const float KIND_SHADOW = 1.0;
const float KIND_GLYPH = 2.0;
const float KIND_IMAGE = 3.0;
const float KIND_SEGMENT = 4.0;
const float KIND_TRAPEZOID = 5.0;
const float KIND_ARC = 6.0;
const float KIND_HALF = 0.5;
const uint CAP_ROUND = 1u;
const uint CAP_SQUARE = 2u;
const uint JOIN_MITER = 0u;
const uint JOIN_ROUND = 1u;
const uint START_JOINT = 16u;
const uint END_JOINT = 32u;
const uint LEFT_SIDE = 1u;
const uint RIGHT_SIDE = 2u;
const uint PART_REFLEX = 1u;
const uint PART_WHOLE = 2u;
const float MITER_LIMIT = 4.0;

layout(std140) uniform Viewport_block_0Vertex { Viewport _group_0_binding_0_vs; };

layout(location = 0) in vec4 _p2vs_location0;
layout(location = 1) in vec4 _p2vs_location1;
layout(location = 2) in vec4 _p2vs_location2;
layout(location = 3) in vec4 _p2vs_location3;
layout(location = 4) in vec4 _p2vs_location4;
layout(location = 5) in vec4 _p2vs_location5;
layout(location = 6) in vec4 _p2vs_location6;
flat out vec4 _vs2fs_location0;
flat out vec4 _vs2fs_location1;
flat out vec4 _vs2fs_location2;
flat out vec4 _vs2fs_location3;
flat out vec4 _vs2fs_location4;
flat out vec4 _vs2fs_location5;
flat out vec4 _vs2fs_location6;

void main() {
    uint corner_index = uint(gl_VertexID);
    Instance instance = Instance(_p2vs_location0, _p2vs_location1, _p2vs_location2, _p2vs_location3, _p2vs_location4, _p2vs_location5, _p2vs_location6);
    Varyings out_ = Varyings(vec4(0.0), vec4(0.0), vec4(0.0), vec4(0.0), vec4(0.0), vec4(0.0), vec4(0.0), vec4(0.0));
    vec2 corner = vec2(float((corner_index & 1u)), float((corner_index >> 1u)));
    float grow = ((instance.params.x < 0.5) ? 1.0 : 0.0);
    vec2 pixel = ((instance.rect.xy - vec2(grow, grow)) + (corner * (instance.rect.zw + vec2((2.0 * grow), (2.0 * grow)))));
    float _e34 = _group_0_binding_0_vs.inverse_size.x;
    float _e44 = _group_0_binding_0_vs.inverse_size.y;
    vec2 clip_space = vec2((((pixel.x * _e34) * 2.0) - 1.0), (1.0 - ((pixel.y * _e44) * 2.0)));
    out_.position = vec4(clip_space, 0.0, 1.0);
    out_.rect = instance.rect;
    out_.radii = instance.radii;
    out_.params = instance.params;
    out_.extra = instance.extra;
    out_.clip = instance.clip;
    out_.fill = instance.fill;
    out_.edge = instance.edge;
    Varyings _e70 = out_;
    gl_Position = _e70.position;
    _vs2fs_location0 = _e70.rect;
    _vs2fs_location1 = _e70.radii;
    _vs2fs_location2 = _e70.params;
    _vs2fs_location3 = _e70.extra;
    _vs2fs_location4 = _e70.clip;
    _vs2fs_location5 = _e70.fill;
    _vs2fs_location6 = _e70.edge;
    return;
}

#version 300 es

precision highp float;
precision highp int;

struct Varyings {
    vec4 position;
    vec4 rect;
    vec4 radii;
    vec4 params;
    vec4 extra;
    vec4 clip;
    vec4 fill;
    vec4 edge;
};
const float KIND_SHADOW = 1.0;
const float KIND_GLYPH = 2.0;
const float KIND_IMAGE = 3.0;
const float KIND_SEGMENT = 4.0;
const float KIND_TRAPEZOID = 5.0;
const float KIND_ARC = 6.0;
const float KIND_HALF = 0.5;
const uint CAP_ROUND = 1u;
const uint CAP_SQUARE = 2u;
const uint JOIN_MITER = 0u;
const uint JOIN_ROUND = 1u;
const uint START_JOINT = 16u;
const uint END_JOINT = 32u;
const uint LEFT_SIDE = 1u;
const uint RIGHT_SIDE = 2u;
const uint PART_REFLEX = 1u;
const uint PART_WHOLE = 2u;
const float MITER_LIMIT = 4.0;

uniform highp sampler2D _group_0_binding_1_fs;
uniform float jui_height;

flat in vec4 _vs2fs_location0;
flat in vec4 _vs2fs_location1;
flat in vec4 _vs2fs_location2;
flat in vec4 _vs2fs_location3;
flat in vec4 _vs2fs_location4;
flat in vec4 _vs2fs_location5;
flat in vec4 _vs2fs_location6;
layout(location = 0) out vec4 _fs2p_location0;

float rounded_rect_distance(vec2 local_3, vec2 half_size, vec4 radii) {
    float radius = ((local_3.x >= 0.0) ? ((local_3.y >= 0.0) ? radii.z : radii.y) : ((local_3.y >= 0.0) ? radii.w : radii.x));
    vec2 offset_2 = ((abs(local_3) - half_size) + vec2(radius, radius));
    return ((min(max(offset_2.x, offset_2.y), 0.0) + length(max(offset_2, vec2(0.0, 0.0)))) - radius);
}

float coverage(float distance_) {
    return clamp((0.5 - distance_), 0.0, 1.0);
}

float median_of_three(vec3 colour_1) {
    return max(min(colour_1.x, colour_1.y), min(max(colour_1.x, colour_1.y), colour_1.z));
}

float error_function(float value) {
    float magnitude = abs(value);
    float ratio = (1.0 / (1.0 + (0.3275911 * magnitude)));
    float series = (((((((((1.0614054 * ratio) - 1.4531521) * ratio) + 1.4214138) * ratio) - 0.28449672) * ratio) + 0.2548296) * ratio);
    return (sign(value) * (1.0 - (series * exp((-(magnitude) * magnitude)))));
}

float gauss_span(float low, float high, float sigma) {
    float scale = (1.0 / (sigma * 1.4142135));
    float _e8 = error_function((high * scale));
    float _e10 = error_function((low * scale));
    return (0.5 * (_e8 - _e10));
}

float rounded_half_width(float offset_y, vec2 half_size_1, float corner) {
    float radius_1 = min(corner, min(half_size_1.x, half_size_1.y));
    float into_corner = (abs(offset_y) - (half_size_1.y - radius_1));
    if ((into_corner <= 0.0)) {
        return half_size_1.x;
    }
    if ((into_corner >= radius_1)) {
        return 0.0;
    }
    return ((half_size_1.x - radius_1) + sqrt(max(((radius_1 * radius_1) - (into_corner * into_corner)), 0.0)));
}

float shadow_sample(vec2 delta, vec2 half_size_2, float corner_1, float sigma_1, float sample_y) {
    float _e5 = rounded_half_width(sample_y, half_size_2, corner_1);
    if ((_e5 <= 0.0)) {
        return 0.0;
    }
    float _e14 = gauss_span((-(_e5) - delta.x), (_e5 - delta.x), sigma_1);
    float normalised = ((delta.y - sample_y) / sigma_1);
    return ((_e14 * exp(((-0.5 * normalised) * normalised))) / (sigma_1 * 2.5066283));
}

float shadow_coverage(vec2 delta_1, vec2 half_size_3, float corner_2, float sigma_2) {
    float low_1 = max(-(half_size_3.y), (delta_1.y - (3.0 * sigma_2)));
    float high_1 = min(half_size_3.y, (delta_1.y + (3.0 * sigma_2)));
    if ((high_1 <= low_1)) {
        return 0.0;
    }
    float middle = ((low_1 + high_1) * 0.5);
    float extent = ((high_1 - low_1) * 0.5);
    float _e25 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, middle);
    float _e29 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle - (0.40584517 * extent)));
    float _e33 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle + (0.40584517 * extent)));
    float inner = (_e29 + _e33);
    float _e38 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle - (0.7415312 * extent)));
    float _e42 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle + (0.7415312 * extent)));
    float between = (_e38 + _e42);
    float _e47 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle - (0.9491079 * extent)));
    float _e51 = shadow_sample(delta_1, half_size_3, corner_2, sigma_2, (middle + (0.9491079 * extent)));
    float outer = (_e47 + _e51);
    float total = ((((_e25 * 0.41795918) + (inner * 0.38183004)) + (between * 0.2797054)) + (outer * 0.12948497));
    return clamp((total * extent), 0.0, 1.0);
}

vec4 premultiply(vec4 colour_2) {
    return vec4((colour_2.xyz * colour_2.w), colour_2.w);
}

vec4 box_colour(vec2 pixel, Varyings in_1) {
    vec2 half_size_4 = (in_1.rect.zw * 0.5);
    float _e11 = rounded_rect_distance(((pixel - in_1.rect.xy) - half_size_4), half_size_4, in_1.radii);
    float circle = (length((pixel - in_1.extra.xy)) - in_1.extra.z);
    float distance_4 = ((in_1.extra.z > 0.0) ? max(_e11, circle) : _e11);
    float _e28 = coverage((distance_4 + in_1.params.y));
    vec4 _e30 = premultiply(in_1.edge);
    vec4 _e32 = premultiply(in_1.fill);
    float _e34 = coverage(distance_4);
    return (mix(_e30, _e32, _e28) * _e34);
}

vec4 shadow_colour(vec2 pixel_1, Varyings in_2) {
    vec2 half_size_5 = (in_2.extra.zw * 0.5);
    vec2 delta_2 = ((pixel_1 - in_2.extra.xy) - half_size_5);
    vec4 _e11 = premultiply(in_2.fill);
    float _e16 = shadow_coverage(delta_2, half_size_5, in_2.radii.x, in_2.params.z);
    return (_e11 * _e16);
}

vec2 texture_point(vec2 pixel_2, Varyings in_3) {
    vec2 fraction = ((pixel_2 - in_3.rect.xy) / in_3.rect.zw);
    return mix(in_3.extra.xy, in_3.extra.zw, fraction);
}

vec4 image_colour(vec2 pixel_3, Varyings in_4) {
    vec2 half_size_6 = (in_4.rect.zw * 0.5);
    float _e11 = rounded_rect_distance(((pixel_3 - in_4.rect.xy) - half_size_6), half_size_6, in_4.radii);
    vec2 _e14 = texture_point(pixel_3, in_4);
    vec4 texel = textureLod(_group_0_binding_1_fs, vec2(_e14), 0.0);
    float _e19 = coverage(_e11);
    return (texel * (in_4.fill.w * _e19));
}

vec4 glyph_colour(vec2 pixel_4, Varyings in_5) {
    vec2 _e4 = texture_point(pixel_4, in_5);
    vec4 texel_1 = textureLod(_group_0_binding_1_fs, vec2(_e4), 0.0);
    float _e8 = median_of_three(texel_1.xyz);
    vec4 _e10 = premultiply(in_5.fill);
    return (_e10 * clamp((((_e8 - 0.5) * in_5.params.z) + 0.5), 0.0, 1.0));
}

uint code_of(float value_1) {
    return uint(floor((value_1 + 0.5)));
}

vec2 diamond_direction(float diamond) {
    if ((diamond < 1.0)) {
        return vec2((1.0 - diamond), diamond);
    }
    if ((diamond < 2.0)) {
        return vec2((1.0 - diamond), (2.0 - diamond));
    }
    if ((diamond < 3.0)) {
        return vec2((diamond - 3.0), (2.0 - diamond));
    }
    return vec2((diamond - 3.0), (diamond - 4.0));
}

vec2 unit_direction(float diamond_1) {
    vec2 _e1 = diamond_direction(diamond_1);
    float size = sqrt(((_e1.x * _e1.x) + (_e1.y * _e1.y)));
    return (_e1 / vec2(size));
}

float length_of(float across, float down) {
    return sqrt(((across * across) + (down * down)));
}

float cap_distance(float beyond, float offset, float half_width, uint cap) {
    if ((cap == CAP_ROUND)) {
        float _e8 = length_of(max(beyond, 0.0), offset);
        return (_e8 - half_width);
    }
    return ((cap == CAP_SQUARE) ? (beyond - half_width) : beyond);
}

float join_distance(vec2 relative, vec2 direction, vec2 plane, float half_width_1, uint join) {
    bool local_4 = false;
    if ((join == JOIN_ROUND)) {
        float _e9 = length_of(relative.x, relative.y);
        return (_e9 - half_width_1);
    }
    vec2 normal = vec2(-(direction.y), direction.x);
    vec2 mitre = vec2(-(plane.y), plane.x);
    float cosine = abs(((direction.x * plane.x) + (direction.y * plane.y)));
    float strip = (abs(((relative.x * normal.x) + (relative.y * normal.y))) - half_width_1);
    if ((join == JOIN_MITER)) {
        local_4 = ((cosine * MITER_LIMIT) >= 1.0);
    } else {
        local_4 = false;
    }
    bool _e45 = local_4;
    if (_e45) {
        return strip;
    }
    return max(strip, (abs(((relative.x * mitre.x) + (relative.y * mitre.y))) - (half_width_1 * cosine)));
}

float dash_distance(Varyings in_6, float along, float offset_1, uint cap_1) {
    float dash = in_6.radii.z;
    float period = (dash + in_6.radii.w);
    float place = (along - (period * floor((along / period))));
    float outside = ((place < dash) ? -(min(place, (dash - place))) : min((place - dash), (period - place)));
    float _e23 = cap_distance(outside, offset_1, in_6.params.y, cap_1);
    return _e23;
}

vec4 segment_colour(vec2 pixel_5, Varyings in_7) {
    float distance_1 = 0.0;
    vec2 start = in_7.extra.xy;
    vec2 end = in_7.extra.zw;
    float _e12 = length_of((end.x - start.x), (end.y - start.y));
    float length_ = max(_e12, 1e-6);
    vec2 direction_1 = vec2(((end.x - start.x) / length_), ((end.y - start.y) / length_));
    vec2 from_start = (pixel_5 - start);
    vec2 from_end = (pixel_5 - end);
    float along_1 = ((from_start.x * direction_1.x) + (from_start.y * direction_1.y));
    float offset_3 = ((from_start.x * -(direction_1.y)) + (from_start.y * direction_1.x));
    float half_width_2 = in_7.params.y;
    uint _e45 = code_of(in_7.params.z);
    uint cap_2 = (_e45 & 3u);
    uint join_1 = ((_e45 >> 2u) & 3u);
    distance_1 = (abs(offset_3) - half_width_2);
    if (((_e45 & START_JOINT) == 0u)) {
        float _e59 = distance_1;
        float _e61 = cap_distance(-(along_1), offset_3, half_width_2, cap_2);
        distance_1 = max(_e59, _e61);
    } else {
        vec2 _e65 = unit_direction(in_7.radii.x);
        if ((((from_start.x * _e65.x) + (from_start.y * _e65.y)) < 0.0)) {
            return vec4(0.0, 0.0, 0.0, 0.0);
        }
        float _e80 = distance_1;
        float _e81 = join_distance(from_start, direction_1, _e65, half_width_2, join_1);
        distance_1 = ((along_1 < 0.0) ? _e81 : _e80);
    }
    if (((_e45 & END_JOINT) == 0u)) {
        float _e89 = distance_1;
        float _e91 = cap_distance((along_1 - length_), offset_3, half_width_2, cap_2);
        distance_1 = max(_e89, _e91);
    } else {
        vec2 _e95 = unit_direction(in_7.radii.y);
        if ((((from_end.x * _e95.x) + (from_end.y * _e95.y)) >= 0.0)) {
            return vec4(0.0, 0.0, 0.0, 0.0);
        }
        float _e110 = distance_1;
        float _e111 = join_distance(from_end, direction_1, _e95, half_width_2, join_1);
        distance_1 = ((along_1 > length_) ? _e111 : _e110);
    }
    if ((in_7.radii.z > 0.0)) {
        float _e118 = distance_1;
        float _e122 = dash_distance(in_7, (in_7.params.w + along_1), offset_3, cap_2);
        distance_1 = max(_e118, _e122);
    }
    vec4 _e125 = premultiply(in_7.fill);
    float _e126 = distance_1;
    float _e127 = coverage(_e126);
    return (_e125 * _e127);
}

float gradient_weight(vec2 pixel_6, Varyings in_8) {
    vec2 span = (in_8.radii.zw - in_8.radii.xy);
    vec2 relative_1 = (pixel_6 - in_8.radii.xy);
    float extent_1 = ((span.x * span.x) + (span.y * span.y));
    return ((extent_1 > 0.0) ? clamp((((relative_1.x * span.x) + (relative_1.y * span.y)) / extent_1), 0.0, 1.0) : 0.0);
}

vec4 trapezoid_colour(vec2 pixel_7, Varyings in_9) {
    bool local_5 = false;
    bool local_6 = false;
    bool local_7 = false;
    float distance_2 = 0.0;
    uint _e4 = code_of(in_9.params.w);
    float left = in_9.params.y;
    float right = in_9.params.z;
    if (((_e4 & LEFT_SIDE) == 0u)) {
        local_5 = (pixel_7.x < left);
    } else {
        local_5 = false;
    }
    bool _e18 = local_5;
    if (!(_e18)) {
        if (((_e4 & RIGHT_SIDE) == 0u)) {
            local_7 = (pixel_7.x >= right);
        } else {
            local_7 = false;
        }
        bool _e31 = local_7;
        local_6 = _e31;
    } else {
        local_6 = true;
    }
    bool _e33 = local_6;
    if (_e33) {
        return vec4(0.0, 0.0, 0.0, 0.0);
    }
    float width = (right - left);
    float fraction_1 = ((pixel_7.x - left) / width);
    float top = ((in_9.extra.x * (1.0 - fraction_1)) + (in_9.extra.y * fraction_1));
    float bottom = ((in_9.extra.z * (1.0 - fraction_1)) + (in_9.extra.w * fraction_1));
    float _e70 = length_of(1.0, ((in_9.extra.y - in_9.extra.x) / width));
    float above = ((top - pixel_7.y) / _e70);
    float _e81 = length_of(1.0, ((in_9.extra.w - in_9.extra.z) / width));
    float below = ((pixel_7.y - bottom) / _e81);
    distance_2 = max(above, below);
    float _e85 = distance_2;
    float _e86 = distance_2;
    distance_2 = (((_e4 & LEFT_SIDE) != 0u) ? max(_e86, (left - pixel_7.x)) : _e85);
    float _e95 = distance_2;
    float _e96 = distance_2;
    distance_2 = (((_e4 & RIGHT_SIDE) != 0u) ? max(_e96, (pixel_7.x - right)) : _e95);
    float _e105 = gradient_weight(pixel_7, in_9);
    vec4 colour_3 = ((in_9.fill * (1.0 - _e105)) + (in_9.edge * _e105));
    vec4 _e113 = premultiply(colour_3);
    float _e114 = distance_2;
    float _e115 = coverage(_e114);
    return (_e113 * _e115);
}

vec4 arc_colour(vec2 pixel_8, Varyings in_10) {
    float distance_3 = 0.0;
    vec2 relative_2 = (pixel_8 - in_10.extra.xy);
    float _e7 = length_of(relative_2.x, relative_2.y);
    distance_3 = (_e7 - in_10.extra.z);
    float _e12 = distance_3;
    float _e13 = distance_3;
    distance_3 = ((in_10.extra.w > 0.0) ? max(_e13, (in_10.extra.w - _e7)) : _e12);
    uint _e25 = code_of(in_10.radii.z);
    if ((_e25 != PART_WHOLE)) {
        vec2 _e30 = unit_direction(in_10.radii.x);
        vec2 _e33 = unit_direction(in_10.radii.y);
        float from_start_1 = -(((_e30.x * relative_2.y) - (_e30.y * relative_2.x)));
        float to_end = ((_e33.x * relative_2.y) - (_e33.y * relative_2.x));
        float _e49 = distance_3;
        distance_3 = max(_e49, ((_e25 == PART_REFLEX) ? min(from_start_1, to_end) : max(from_start_1, to_end)));
    }
    vec4 _e57 = premultiply(in_10.fill);
    float _e58 = distance_3;
    float _e59 = coverage(_e58);
    return (_e57 * _e59);
}

vec4 shape_colour(vec2 pixel_9, Varyings in_11) {
    if ((in_11.params.x > 5.5)) {
        vec4 _e6 = arc_colour(pixel_9, in_11);
        return _e6;
    }
    if ((in_11.params.x > 4.5)) {
        vec4 _e11 = trapezoid_colour(pixel_9, in_11);
        return _e11;
    }
    vec4 _e12 = segment_colour(pixel_9, in_11);
    return _e12;
}

void main() {
    Varyings in_ = Varyings(vec4(gl_FragCoord.x, jui_height - gl_FragCoord.y, gl_FragCoord.zw), _vs2fs_location0, _vs2fs_location1, _vs2fs_location2, _vs2fs_location3, _vs2fs_location4, _vs2fs_location5, _vs2fs_location6);
    bool local = false;
    bool local_1 = false;
    bool local_2 = false;
    vec4 colour = vec4(0.0);
    vec2 pixel_10 = in_.position.xy;
    if ((pixel_10.x >= in_.clip.x)) {
        local = (pixel_10.y >= in_.clip.y);
    } else {
        local = false;
    }
    bool _e14 = local;
    if (_e14) {
        local_1 = (pixel_10.x < in_.clip.z);
    } else {
        local_1 = false;
    }
    bool _e22 = local_1;
    if (_e22) {
        local_2 = (pixel_10.y < in_.clip.w);
    } else {
        local_2 = false;
    }
    bool inside = local_2;
    if ((in_.params.x > 3.5)) {
        vec4 _e36 = shape_colour(pixel_10, in_);
        colour = _e36;
    } else {
        if ((in_.params.x > 2.5)) {
            vec4 _e41 = image_colour(pixel_10, in_);
            colour = _e41;
        } else {
            if ((in_.params.x > 1.5)) {
                vec4 _e46 = glyph_colour(pixel_10, in_);
                colour = _e46;
            } else {
                if ((in_.params.x > 0.5)) {
                    vec4 _e51 = shadow_colour(pixel_10, in_);
                    colour = _e51;
                } else {
                    vec4 _e52 = box_colour(pixel_10, in_);
                    colour = _e52;
                }
            }
        }
    }
    vec4 _e58 = colour;
    _fs2p_location0 = (inside ? _e58 : vec4(0.0, 0.0, 0.0, 0.0));
    return;
}


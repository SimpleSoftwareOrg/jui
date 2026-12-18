#include "core.h"

enum {
    quad_cap = 4096,
    focus_cap = 256,
    semantic_cap = 1024
};

static const uint32_t fnv_offset = 2166136261;
static const uint32_t fnv_prime = 16777619;

typedef struct {
    float rect[4];
    uint32_t fill;
    uint32_t edge;
    float shape[4];
    float atlas_rect[4];
} QuadInstance;

typedef struct {
    uint32_t fill;
    uint32_t edge;
    uint32_t radius;
} BoxStyle;

typedef struct {
    SdkNode node;
    SdkPoint point;
    SdkSize size;
} FocusEntry;

typedef struct {
    SdkNode node;
    uint32_t role;
    uint32_t slot;
} SemanticEntry;

static const uint32_t theme_tokens[sdk_token_count] = {8, 12, 32, 6};
static const uint32_t style_advance[sdk_style_count] = {7, 8, 6};
static const uint32_t style_line[sdk_style_count] = {16, 16, 14};
static const uint32_t style_colour[sdk_style_count] = {0xe0000000u, 0xff000000u, 0x73000000u};
static const BoxStyle box_styles[sdk_box_count] = {
    {0xffffffffu, 0xfff0f0f0u, 8}, {0xffffffffu, 0xffd9d9d9u, 6}, {0xffff7716u, 0xffff7716u, 6},
    {0xffff7716u, 0x00000000u, 2}, {0xffd9d9d9u, 0x00000000u, 0}, {0xfff5f5f5u, 0xffe8e8e8u, 6},
};

static QuadInstance quads[quad_cap];
static FocusEntry focus_order[focus_cap];
static SemanticEntry semantics[semantic_cap];
static uint32_t quad_used;
static uint32_t focus_used;
static uint32_t semantic_used;

void sdk_reset_frame(void) {
    quad_used = 0;
    focus_used = 0;
    semantic_used = 0;
}

uint32_t sdk_quads(void) {
    return quad_used;
}

uint32_t sdk_token(uint32_t token) {
    return token < sdk_token_count ? theme_tokens[token] : 0;
}

static void push_quad(SdkPoint point, SdkSize size, uint32_t fill, uint32_t edge) {
    if (quad_used >= quad_cap) {
        return;
    }
    QuadInstance *quad = &quads[quad_used++];
    quad->rect[0] = (float)sdk_left(point);
    quad->rect[1] = (float)sdk_top(point);
    quad->rect[2] = (float)sdk_width(size);
    quad->rect[3] = (float)sdk_height(size);
    quad->fill = fill;
    quad->edge = edge;
    for (uint32_t i = 0; i < 4; i++) {
        quad->shape[i] = 0;
        quad->atlas_rect[i] = 0;
    }
}

void sdk_rect(SdkPoint point, SdkSize size, uint32_t box) {
    if (box >= sdk_box_count) {
        return;
    }
    push_quad(point, size, box_styles[box].fill, box_styles[box].edge);
    if (quad_used > 0) {
        quads[quad_used - 1].shape[0] = (float)box_styles[box].radius;
        quads[quad_used - 1].shape[1] = 1;
    }
}

SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style) {
    const char *bytes = 0;
    uint32_t length = core_text(node, slot, &bytes);
    style = style < sdk_style_count ? style : sdk_style_body;
    return sdk_size(length * style_advance[style], style_line[style]);
}

static void glyph(SdkPoint point, uint32_t style, char letter) {
    uint32_t before = quad_used;
    push_quad(point, sdk_size(style_advance[style] - 1, style_line[style]), style_colour[style], 0);
    if (quad_used > before) {
        quads[before].atlas_rect[0] = (float)(uint8_t)letter;
    }
}

void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style) {
    const char *bytes = 0;
    uint32_t length = core_text(node, slot, &bytes);
    style = style < sdk_style_count ? style : sdk_style_body;
    for (uint32_t i = 0; i < length; i++) {
        if (bytes[i] != ' ') {
            glyph(sdk_point(sdk_left(point) + i * style_advance[style], sdk_top(point)), style, bytes[i]);
        }
    }
}

void sdk_focus(SdkNode node, SdkPoint point, SdkSize size) {
    if (focus_used < focus_cap) {
        focus_order[focus_used++] = (FocusEntry){node, point, size};
    }
}

void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot) {
    if (semantic_used < semantic_cap) {
        semantics[semantic_used++] = (SemanticEntry){node, role, slot};
    }
}

static uint32_t hash_bytes(uint32_t hash, const void *data, uint32_t length) {
    const uint8_t *bytes = data;
    for (uint32_t i = 0; i < length; i++) {
        hash = (hash ^ bytes[i]) * fnv_prime;
    }
    return hash;
}

uint32_t sdk_digest(void) {
    uint32_t hash = hash_bytes(fnv_offset, quads, quad_used * (uint32_t)sizeof quads[0]);
    hash = hash_bytes(hash, focus_order, focus_used * (uint32_t)sizeof focus_order[0]);
    return hash_bytes(hash, semantics, semantic_used * (uint32_t)sizeof semantics[0]);
}

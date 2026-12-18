#ifndef JUI_PACKAGES_SDK_H
#define JUI_PACKAGES_SDK_H

#include <stdint.h>

typedef uint32_t SdkNode;
typedef uint32_t SdkPoint;
typedef uint32_t SdkSize;

enum {
    sdk_text_primary = 0,
    sdk_text_secondary = 1,
    sdk_text_slots = 2,
    sdk_number_variant = 0,
    sdk_number_extent = 1,
    sdk_number_slots = 2
};

enum {
    sdk_style_body = 0,
    sdk_style_strong = 1,
    sdk_style_caption = 2,
    sdk_style_count = 3
};

enum {
    sdk_box_surface = 0,
    sdk_box_button = 1,
    sdk_box_button_primary = 2,
    sdk_box_bar = 3,
    sdk_box_axis = 4,
    sdk_box_placeholder = 5,
    sdk_box_count = 6
};

enum {
    sdk_token_gap = 0,
    sdk_token_padding = 1,
    sdk_token_control_height = 2,
    sdk_token_bar_width = 3,
    sdk_token_count = 4
};

enum {
    sdk_role_text = 1,
    sdk_role_button = 2,
    sdk_role_group = 3,
    sdk_role_image = 4
};

typedef SdkSize (*SdkMeasure)(SdkNode node);
typedef void (*SdkPaint)(SdkNode node, SdkPoint point, SdkSize size);

typedef struct {
    SdkMeasure measure;
    SdkPaint paint;
} SdkComponent;

typedef struct {
    uint32_t abi_hash;
    uint32_t catalog_hash;
    uint32_t component_count;
    const SdkComponent *components;
} SdkPackage;

uint32_t sdk_child_count(SdkNode node);
SdkNode sdk_child(SdkNode node, uint32_t index);
SdkSize sdk_child_size(SdkNode child);
void sdk_place(SdkNode child, SdkPoint point, SdkSize size);
int32_t sdk_number(SdkNode node, uint32_t slot);
uint32_t sdk_data_count(SdkNode node);
int32_t sdk_data_value(SdkNode node, uint32_t index);
SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style);
void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style);
void sdk_rect(SdkPoint point, SdkSize size, uint32_t box);
uint32_t sdk_token(uint32_t token);
void sdk_focus(SdkNode node, SdkPoint point, SdkSize size);
void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot);

static inline SdkSize sdk_size(uint32_t width, uint32_t height) {
    return width << 16 | (height & 0xffffu);
}

static inline uint32_t sdk_width(SdkSize size) {
    return size >> 16;
}

static inline uint32_t sdk_height(SdkSize size) {
    return size & 0xffffu;
}

static inline SdkPoint sdk_point(uint32_t left, uint32_t top) {
    return left << 16 | (top & 0xffffu);
}

static inline uint32_t sdk_left(SdkPoint point) {
    return point >> 16;
}

static inline uint32_t sdk_top(SdkPoint point) {
    return point & 0xffffu;
}

#endif

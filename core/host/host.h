#ifndef JUI_CORE_HOST_HOST_H
#define JUI_CORE_HOST_HOST_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"

__attribute__((warn_unused_result)) uint32_t jui_host_text_size_raw(const uint8_t *bytes, uint32_t length, uint32_t style,
                                                                    uint32_t max_width);
__attribute__((warn_unused_result)) uint32_t jui_host_text_offset_raw(const uint8_t *bytes, uint32_t length, uint32_t style,
                                                                      uint32_t index);
__attribute__((warn_unused_result)) uint32_t jui_host_text_index_raw(const uint8_t *bytes, uint32_t length, uint32_t style,
                                                                     uint32_t offset);
__attribute__((warn_unused_result)) uint32_t jui_host_text_point(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t index);
__attribute__((warn_unused_result)) uint32_t jui_host_text_hit(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t point);
__attribute__((warn_unused_result)) uint32_t jui_host_token(uint32_t token);

__attribute__((warn_unused_result)) static inline uint32_t jui_host_text_size(JuiBytes text, uint32_t style, uint32_t max_width) {
    return jui_host_text_size_raw(text.bytes, text.length, style, max_width);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_host_text_offset(JuiBytes text, uint32_t style, uint32_t index) {
    return jui_host_text_offset_raw(text.bytes, text.length, style, index);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_host_text_index(JuiBytes text, uint32_t style, uint32_t offset) {
    return jui_host_text_index_raw(text.bytes, text.length, style, offset);
}

typedef struct {
    int32_t across;
    int32_t down;
    int32_t blur;
    int32_t spread;
    uint32_t colour;
} JuiHostShadow;

__attribute__((warn_unused_result)) bool jui_host_shadow(uint32_t layer, JuiHostShadow *shadow);
void jui_host_phone(bool on_phone);

typedef enum {
    jui_motion_cluster_next,
    jui_motion_cluster_previous,
    jui_motion_word_next,
    jui_motion_word_previous,
    jui_motion_word_start,
    jui_motion_word_end
} JuiMotion;

typedef struct {
    uint8_t theme;
    uint8_t mode;
    uint8_t density;
    uint8_t high_contrast;
    uint8_t reduced_motion;
    uint8_t phone;
    uint16_t text_scale_percent;
} JuiHostTheme;

__attribute__((warn_unused_result)) uint32_t jui_host_text_move_raw(const uint8_t *bytes, uint32_t length, uint32_t index,
                                                                    JuiMotion motion);

__attribute__((warn_unused_result)) static inline uint32_t jui_host_text_move(JuiBytes text, uint32_t index, JuiMotion motion) {
    return jui_host_text_move_raw(text.bytes, text.length, index, motion);
}
__attribute__((warn_unused_result)) bool jui_host_theme(uint32_t theme, uint32_t mode, uint32_t density);
__attribute__((warn_unused_result)) uint32_t jui_host_theme_id(void);
__attribute__((warn_unused_result)) uint32_t jui_host_mode(void);
__attribute__((warn_unused_result)) bool jui_host_preferences(uint32_t mode, uint32_t contrast, uint32_t motion, uint32_t text_scale);
__attribute__((warn_unused_result)) JuiHostTheme jui_host_theme_state(void);
__attribute__((warn_unused_result)) bool jui_host_theme_restore(const JuiHostTheme *state);

#endif

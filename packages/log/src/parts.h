#ifndef JUI_PACKAGES_LOG_SRC_PARTS_H
#define JUI_PACKAGES_LOG_SRC_PARTS_H

#include <stdbool.h>

#include "catalog.h"
#include "packages/log/log.h"

enum {
    log_rows_default = 12,
    log_width_default = 480,
    log_false_length = 5,
    log_toggle_shift = 31,
    log_position_mask = 2147483647,
    log_jump_row = 2147483645,
    log_more_row = 2147483646,
    log_half_range = 1073741823,
    log_decimal = 10,
    log_twice = 2,
    log_text_most = 6144,
    log_side_step = 40,
    log_jump_touch = 44,
    log_jump_drawn = 32,
    log_icon_down = 59,
    log_side_mask = 65535,
    log_wide = 65536
};

typedef struct {
    uint32_t kept;
    uint32_t low;
    uint32_t before;
    uint32_t rows;
    uint32_t fit;
    uint32_t last;
    uint32_t top;
    bool notice;
    bool jump;
    bool more;
} LogLayout;

typedef struct {
    uint32_t rows;
    bool more;
} LogFit;

typedef struct {
    uint32_t rows;
    uint32_t used;
} LogBack;

__attribute__((warn_unused_result)) uint32_t log_line_height(void);
__attribute__((warn_unused_result)) bool log_following(SdkNode node);
void log_follow(SdkNode node, bool following, uint32_t top);
__attribute__((warn_unused_result)) uint32_t log_font_style(SdkNode node);
__attribute__((warn_unused_result)) uint32_t log_text_width(SdkNode node);
__attribute__((warn_unused_result)) bool log_overflows(SdkNode node);
__attribute__((warn_unused_result)) uint32_t log_more_bytes(uint32_t more);
__attribute__((warn_unused_result)) LogFit log_rows_after(SdkNode node, uint32_t first, uint32_t end, uint32_t most);
__attribute__((warn_unused_result)) uint32_t log_row_bytes(SdkNode node, uint32_t index);
__attribute__((warn_unused_result)) LogBack log_rows_before(SdkNode node, uint32_t low, uint32_t end, uint32_t most);
__attribute__((warn_unused_result)) LogLayout log_layout(SdkNode node, uint32_t height);
__attribute__((warn_unused_result)) uint32_t log_height(SdkNode node);
__attribute__((warn_unused_result)) LogLayout log_shown(SdkNode node, uint32_t *widest);
__attribute__((warn_unused_result)) uint32_t log_side(SdkNode node, uint32_t widest);
__attribute__((warn_unused_result)) uint32_t log_side_to(SdkNode node, uint32_t place);
__attribute__((warn_unused_result)) uint32_t log_slid(SdkNode node, uint32_t amount, bool back);
__attribute__((warn_unused_result)) SdkPoint log_jump_corner(SdkNode node, uint32_t widest);
__attribute__((warn_unused_result)) bool log_on_jump(SdkNode node, SdkPoint point, uint32_t widest);
void log_view_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize log_view_measure(SdkNode node, SdkSize max);
void log_view_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t log_view_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

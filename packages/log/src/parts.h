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
    log_half_range = 1073741823,
    log_decimal = 10
};

typedef struct {
    uint32_t kept;
    uint32_t low;
    uint32_t before;
    uint32_t rows;
    uint32_t top;
    bool notice;
    bool jump;
} LogLayout;

uint32_t log_line_height(void);
bool log_following(SdkNode node);
void log_follow(SdkNode node, bool following, uint32_t top);
uint32_t log_last_top(const LogLayout *layout);
LogLayout log_layout(SdkNode node, uint32_t height);
SdkSize log_view_measure(SdkNode node, SdkSize max);
void log_view_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t log_view_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif

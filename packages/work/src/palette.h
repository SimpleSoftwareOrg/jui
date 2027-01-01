#ifndef JUI_PACKAGES_WORK_SRC_PALETTE_H
#define JUI_PACKAGES_WORK_SRC_PALETTE_H

#include <stdbool.h>

#include "core/sdk/sdk.h"

enum {
    work_palette_writes = sdk_value_lifted,
    palette_narrow_width = 600,
    palette_wide_width = 640,
    palette_max_rows = 100,
    palette_max_drawn = 48,
    palette_throttle_ms = 120,
    palette_wait_ms = 2000,
    palette_step_ms = 16,
    palette_bar_cycle_ms = 1000,
    palette_bar_height = 2,
    palette_search_icon = 40,
    palette_part_field = 1,
    palette_list_row = 0x7FFFFFF0,
    palette_count_row = 0x7FFFFFF1,
    palette_top_divisor = 8,
    palette_height_num = 2,
    palette_height_den = 3,
    palette_halves = 2,
    palette_thirds = 3,
    palette_decimal = 10,
    palette_kept_bytes = 160,
    palette_query_bytes = 48,
    palette_letter_mask = 0xC0,
    palette_letter_inside = 0x80
};

enum {
    pal_flag_open = 1u << 0,
    pal_flag_select = 1u << 1,
    pal_flag_waiting = 1u << 2,
    pal_flag_pending = 1u << 3,
    pal_flag_rows_time = 1u << 4,
    pal_flag_query_time = 1u << 5,
    pal_flag_chosen = 1u << 6,
    pal_flag_spoke = 1u << 7,
    pal_flag_reveal = 1u << 8,
    pal_flag_moved = 1u << 9
};

enum {
    pal_word_choice_hash = 0,
    pal_word_choice_len = 1,
    pal_word_rows_hash = 3,
    pal_word_valid_count = 4,
    pal_word_query_at = 5,
    pal_word_wait_at = 6,
    pal_word_scroll = 7,
    pal_word_spoke_count = 8,
    pal_word_revision = 9,
    pal_word_line_count = 10,
    pal_word_last_q_hash = 11,
    pal_word_last_q_len = 12,
    pal_word_choice_raw = 13
};

typedef struct {
    uint32_t hash;
    uint32_t len;
} PaletteHash;

typedef struct {
    uint16_t raw;
    uint16_t raw_count;
    uint16_t ordinal;
    uint16_t line;
    PaletteHash group;
    bool heading_done;
} PaletteIter;

typedef struct {
    uint16_t raw;
    uint16_t ordinal;
    uint16_t line;
    bool is_heading;
    bool starts_group;
} PaletteItem;

typedef struct {
    SdkPoint box;
    SdkSize size;
    uint16_t field_h;
    uint16_t div_h;
    uint16_t row_h;
    uint16_t heading_h;
    uint16_t body_h;
    bool narrow;
} PaletteLayout;

typedef struct {
    SdkNode node;
    const PaletteLayout *layout;
    const PaletteItem *hovered;
    bool has_hover;
} PaletteDrawCtx;

__attribute__((warn_unused_result)) uint32_t palette_centered(uint32_t outer, uint32_t inner);
void palette_paint_body(const PaletteDrawCtx *ctx);
void palette_expose_all(SdkNode node, const PaletteLayout *layout);
void palette_update_hover(SdkNode node, const PaletteLayout *layout, bool *has_hover, PaletteItem *hovered);

void work_palette_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize work_palette_measure(SdkNode node, SdkSize max);
void work_palette_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t work_palette_event(SdkNode node, uint32_t kind, uint32_t argument);

__attribute__((warn_unused_result)) uint32_t palette_less(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t palette_more(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool palette_open_now(SdkNode node);
__attribute__((warn_unused_result)) bool palette_flag(SdkNode node, uint32_t bit);
void palette_set_flag(SdkNode node, uint32_t bit, bool enabled);
__attribute__((warn_unused_result)) uint32_t palette_mix(uint32_t hash, uint32_t value);
__attribute__((warn_unused_result)) PaletteHash palette_field_hash(SdkNode node, uint32_t raw, const char *field);
__attribute__((warn_unused_result)) PaletteHash palette_slot_hash(SdkNode node, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t palette_part_of(PaletteHash key);
void palette_iter_start(SdkNode node, PaletteIter *iter);
__attribute__((warn_unused_result)) bool palette_iter_next(SdkNode node, PaletteIter *iter, PaletteItem *out);
void palette_sync(SdkNode node, bool force);
__attribute__((warn_unused_result)) bool palette_is_chosen(SdkNode node, uint32_t raw);
__attribute__((warn_unused_result)) bool palette_chosen_item(SdkNode node, PaletteItem *out);
void palette_move(SdkNode node, int32_t delta);
void palette_reveal(SdkNode node, const PaletteLayout *layout);
__attribute__((warn_unused_result)) uint32_t palette_row_by_part(SdkNode node, uint32_t part, bool *found);
__attribute__((warn_unused_result)) bool palette_hit(SdkNode node, const PaletteLayout *layout, SdkPoint where, PaletteItem *out);
__attribute__((warn_unused_result)) SdkSize palette_span(SdkNode node, const PaletteLayout *layout, uint32_t start, uint32_t room);
__attribute__((warn_unused_result)) bool palette_can_enter(SdkNode node, uint32_t raw);
__attribute__((warn_unused_result)) uint32_t palette_shown_word(SdkNode node);
__attribute__((warn_unused_result)) uint8_t *palette_bytes(void);
__attribute__((warn_unused_result)) uint32_t palette_copy(SdkNode node, uint32_t slot, uint32_t start, uint32_t end);
void palette_put(uint32_t length);

#endif

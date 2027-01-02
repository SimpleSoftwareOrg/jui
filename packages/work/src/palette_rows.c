#include "palette.h"

#include "catalog.h"
#include "packages/shared/shared.h"
#include "rt/conv.h"

static const uint32_t fnv_basis = 2166136261u;
static const uint32_t fnv_prime = 16777619u;

uint32_t palette_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t palette_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

bool palette_open_now(SdkNode node) {
    return sdk_number(node, work_palette_open) != 0;
}

bool palette_flag(SdkNode node, uint32_t bit) {
    return (sdk_state(node) & bit) != 0;
}

void palette_set_flag(SdkNode node, uint32_t bit, bool enabled) {
    uint32_t state = sdk_state(node);
    uint32_t next = enabled ? state | bit : state & ~bit;
    if (next != state) {
        sdk_set_state(node, next);
    }
}

uint32_t palette_mix(uint32_t hash, uint32_t value) {
    return (hash ^ value) * fnv_prime;
}

PaletteHash palette_slot_hash(SdkNode node, uint32_t slot) {
    PaletteHash out = {sdk_text_hash(node, slot), sdk_text_length(node, slot)};
    return out;
}

PaletteHash palette_field_hash(SdkNode node, uint32_t raw, const char *field) {
    return palette_slot_hash(node, shared_row_field(node, work_palette_rows, raw, field));
}

uint32_t palette_part_of(PaletteHash key) {
    uint32_t part = palette_mix(key.hash, key.len);
    return part > palette_part_field ? part : part + palette_part_field + 1;
}

static bool same_hash(PaletteHash first, PaletteHash second) {
    return first.hash == second.hash && first.len == second.len;
}

static bool row_valid(SdkNode node, uint32_t raw) {
    return sdk_text_length(node, shared_row_field(node, work_palette_rows, raw, "key")) > 0
        && sdk_text_length(node, shared_row_field(node, work_palette_rows, raw, "label")) > 0;
}

void palette_iter_start(SdkNode node, PaletteIter *iter) {
    uint32_t count = sdk_list_count(node, work_palette_rows);
    *iter = (PaletteIter){0, conv_at_most_u16(palette_less(count, palette_max_rows)), 0, 0, {0, 0}, false};
}

static bool next_valid(SdkNode node, PaletteIter *iter) {
    while (iter->raw < iter->raw_count && !row_valid(node, iter->raw)) {
        iter->raw++;
    }
    return iter->raw < iter->raw_count;
}

bool palette_iter_next(SdkNode node, PaletteIter *iter, PaletteItem *out) {
    if (!next_valid(node, iter)) {
        return false;
    }
    PaletteHash group = palette_field_hash(node, iter->raw, "group");
    bool differs = group.len > 0 && !same_hash(group, iter->group);
    if (differs && !iter->heading_done) {
        *out = (PaletteItem){iter->raw, iter->ordinal, iter->line, true, false};
        iter->line++;
        iter->heading_done = true;
        return true;
    }
    *out = (PaletteItem){iter->raw, iter->ordinal, iter->line, false, differs};
    iter->group = group;
    iter->heading_done = false;
    iter->ordinal++;
    iter->line++;
    iter->raw++;
    return true;
}

static PaletteHash chosen_key(SdkNode node) {
    PaletteHash key = {sdk_word(node, pal_word_choice_hash), sdk_word(node, pal_word_choice_len)};
    return key;
}

static void keep_choice(SdkNode node, uint32_t raw) {
    PaletteHash key = palette_field_hash(node, raw, "key");
    (void)sdk_set_word(node, pal_word_choice_hash, key.hash);
    (void)sdk_set_word(node, pal_word_choice_len, key.len);
    (void)sdk_set_word(node, pal_word_choice_raw, raw);
    palette_set_flag(node, pal_flag_chosen, true);
}

bool palette_is_chosen(SdkNode node, uint32_t raw) {
    return palette_flag(node, pal_flag_chosen) && sdk_word(node, pal_word_choice_raw) == raw;
}

typedef struct {
    uint32_t hash;
    uint32_t valid;
    uint32_t lines;
    PaletteHash group;
    uint32_t first;
    uint32_t found;
} SyncState;

static uint32_t mixed(uint32_t hash, PaletteHash text) {
    return palette_mix(palette_mix(hash, text.hash), text.len);
}

static void scan_row(SdkNode node, uint32_t raw, SyncState *scan, PaletteHash wanted) {
    PaletteHash key = palette_field_hash(node, raw, "key");
    PaletteHash label = key.len > 0 ? palette_field_hash(node, raw, "label") : (PaletteHash){0, 0};
    if (key.len == 0 || label.len == 0) {
        sdk_unshown(node);
        return;
    }
    PaletteHash group = palette_field_hash(node, raw, "group");
    scan->hash = mixed(mixed(mixed(scan->hash, key), label), group);
    if (group.len > 0 && !same_hash(group, scan->group)) {
        scan->lines++;
    }
    scan->group = group;
    scan->lines++;
    scan->valid++;
    scan->first = palette_less(scan->first, raw);
    bool here = same_hash(key, wanted) && (scan->found == palette_max_rows || raw == sdk_word(node, pal_word_choice_raw));
    scan->found = here ? raw : scan->found;
}

static void note_change(SdkNode node, const SyncState *scan) {
    bool known = palette_flag(node, pal_flag_rows_time) && scan->valid == sdk_word(node, pal_word_valid_count);
    if (known && scan->hash == sdk_word(node, pal_word_rows_hash)) {
        return;
    }
    palette_set_flag(node, pal_flag_waiting, false);
    palette_set_flag(node, pal_flag_rows_time | pal_flag_reveal, true);
}

static void choose_again(SdkNode node, const SyncState *scan, bool had_choice) {
    if (scan->valid == 0) {
        palette_set_flag(node, pal_flag_chosen, false);
        return;
    }
    bool kept = had_choice && scan->found < palette_max_rows;
    keep_choice(node, kept ? scan->found : scan->first);
    palette_set_flag(node, kept ? 0 : pal_flag_reveal, true);
}

static void sync_apply(SdkNode node, const SyncState *scan, bool had_choice) {
    note_change(node, scan);
    choose_again(node, scan, had_choice);
    (void)sdk_set_word(node, pal_word_rows_hash, scan->hash);
    (void)sdk_set_word(node, pal_word_valid_count, scan->valid);
    (void)sdk_set_word(node, pal_word_line_count, scan->lines);
    (void)sdk_set_word(node, pal_word_revision, sdk_content_revision());
}

void palette_sync(SdkNode node, bool force) {
    if (!force && palette_flag(node, pal_flag_rows_time) && sdk_content_revision() == sdk_word(node, pal_word_revision)) {
        return;
    }
    uint32_t count = palette_less(sdk_list_count(node, work_palette_rows), palette_max_rows);
    bool had_choice = palette_flag(node, pal_flag_chosen);
    PaletteHash wanted = had_choice ? chosen_key(node) : (PaletteHash){0, 0};
    SyncState scan = {fnv_basis, 0, 0, {0, 0}, palette_max_rows, palette_max_rows};
    for (uint32_t i = 0; i < count; i++) {
        scan_row(node, i, &scan, wanted);
    }
    sync_apply(node, &scan, had_choice);
}

bool palette_chosen_item(SdkNode node, PaletteItem *out) {
    if (!palette_flag(node, pal_flag_chosen)) {
        return false;
    }
    PaletteIter iter;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, out)) {
        if (!out->is_heading && palette_is_chosen(node, out->raw)) {
            return true;
        }
    }
    return false;
}

static uint32_t target_ordinal(uint32_t current, uint32_t count, int32_t delta) {
    if (delta < 0) {
        uint32_t back = (uint32_t)(-delta);
        return current > back ? current - back : 0;
    }
    uint32_t step = (uint32_t)delta;
    uint32_t last = count - 1;
    return step < last - current ? current + step : last;
}

void palette_move(SdkNode node, int32_t delta) {
    uint32_t count = sdk_word(node, pal_word_valid_count);
    PaletteItem item = {0};
    if (count == 0) {
        return;
    }
    uint32_t current = palette_chosen_item(node, &item) ? item.ordinal : 0;
    uint32_t next = target_ordinal(current, count, delta);
    PaletteIter iter;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item)) {
        if (!item.is_heading && item.ordinal == next) {
            keep_choice(node, item.raw);
            palette_set_flag(node, pal_flag_reveal | pal_flag_moved, true);
            return;
        }
    }
}

uint32_t palette_row_by_part(SdkNode node, uint32_t part, bool *found) {
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item)) {
        if (!item.is_heading && palette_part_of(palette_field_hash(node, item.raw, "key")) == part) {
            *found = true;
            return item.raw;
        }
    }
    *found = false;
    return 0;
}

static uint32_t line_height(const PaletteLayout *layout, bool is_heading) {
    return is_heading ? layout->heading_h : layout->row_h;
}

static uint32_t line_bottom(SdkNode node, const PaletteLayout *layout, uint32_t target) {
    PaletteIter iter;
    PaletteItem item;
    uint32_t total = 0;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item)) {
        total += line_height(layout, item.is_heading);
        if (item.line >= target) {
            return total;
        }
    }
    return total;
}

static uint32_t first_with_room(SdkNode node, const PaletteLayout *layout, uint32_t chosen_line) {
    uint32_t bottom = line_bottom(node, layout, chosen_line);
    uint32_t need = bottom > layout->body_h ? bottom - layout->body_h : 0;
    uint32_t top = 0;
    PaletteIter iter;
    PaletteItem item = {0};
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item) && item.line < chosen_line && top < need) {
        top += line_height(layout, item.is_heading);
    }
    return palette_less(item.line, chosen_line);
}

static uint32_t reveal_scroll(SdkNode node, const PaletteLayout *layout, uint32_t chosen_line, bool grouped) {
    uint32_t scroll = sdk_word(node, pal_word_scroll);
    scroll = scroll < sdk_word(node, pal_word_line_count) ? scroll : 0;
    uint32_t want = grouped && chosen_line > 0 ? chosen_line - 1 : chosen_line;
    return want < scroll ? want : palette_more(scroll, first_with_room(node, layout, chosen_line));
}

void palette_reveal(SdkNode node, const PaletteLayout *layout) {
    PaletteItem item;
    if (!palette_flag(node, pal_flag_reveal)) {
        return;
    }
    palette_set_flag(node, pal_flag_reveal, false);
    if (layout->body_h == 0 || !palette_chosen_item(node, &item)) {
        return;
    }
    (void)sdk_set_word(node, pal_word_scroll, reveal_scroll(node, layout, item.line, item.starts_group));
}

bool palette_hit(SdkNode node, const PaletteLayout *layout, SdkPoint where, PaletteItem *out) {
    uint32_t body_top = layout->field_h + layout->div_h;
    uint32_t bottom = 0;
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(node, &iter);
    if (sdk_top(where) < body_top) {
        return false;
    }
    uint32_t start = sdk_word(node, pal_word_scroll);
    uint32_t end = start + sdk_width(palette_span(node, layout, start, layout->body_h));
    while (palette_iter_next(node, &iter, &item) && item.line < end) {
        bottom += item.line >= start ? line_height(layout, item.is_heading) : 0;
        if (sdk_top(where) - body_top < bottom) {
            *out = item;
            return true;
        }
    }
    return false;
}

SdkSize palette_span(SdkNode node, const PaletteLayout *layout, uint32_t start, uint32_t room) {
    uint32_t used = 0;
    uint32_t shown = 0;
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item) && shown < palette_max_drawn) {
        if (item.line < start) {
            continue;
        }
        uint32_t tall = line_height(layout, item.is_heading);
        if (used + tall > room) {
            break;
        }
        used += tall;
        shown++;
    }
    return sdk_size(shown, used);
}

uint32_t palette_shown_word(SdkNode node) {
    return palette_mix(sdk_word(node, pal_word_rows_hash), sdk_word(node, pal_word_scroll)) | 1;
}

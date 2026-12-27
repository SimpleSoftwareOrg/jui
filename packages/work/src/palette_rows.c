#include "palette.h"

#include "catalog.h"
#include "packages/shared/shared.h"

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
    *iter = (PaletteIter){0, (uint16_t)palette_less(count, palette_max_rows), 0, 0, {0, 0}, false};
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

static void keep_choice(SdkNode node, PaletteHash key) {
    (void)sdk_set_word(node, pal_word_choice_hash, key.hash);
    (void)sdk_set_word(node, pal_word_choice_len, key.len);
    palette_set_flag(node, pal_flag_chosen, true);
}

bool palette_is_chosen(SdkNode node, uint32_t raw) {
    return palette_flag(node, pal_flag_chosen) && same_hash(palette_field_hash(node, raw, "key"), chosen_key(node));
}

typedef struct {
    uint32_t hash;
    uint32_t valid;
    uint32_t lines;
    PaletteHash first;
    PaletteHash group;
    bool has_first;
    bool found;
} SyncState;

static void scan_row(SdkNode node, uint32_t raw, SyncState *scan, PaletteHash wanted) {
    PaletteHash key = palette_field_hash(node, raw, "key");
    PaletteHash label = key.len > 0 ? palette_field_hash(node, raw, "label") : (PaletteHash){0, 0};
    if (key.len == 0 || label.len == 0) {
        sdk_unshown(node);
        return;
    }
    PaletteHash group = palette_field_hash(node, raw, "group");
    scan->hash = palette_mix(palette_mix(scan->hash, key.hash), key.len);
    scan->hash = palette_mix(palette_mix(scan->hash, label.hash), label.len);
    scan->hash = palette_mix(palette_mix(scan->hash, group.hash), group.len);
    if (group.len > 0 && !same_hash(group, scan->group)) {
        scan->lines++;
    }
    scan->group = group;
    scan->lines++;
    scan->valid++;
    if (!scan->has_first) {
        scan->first = key;
        scan->has_first = true;
    }
    scan->found = scan->found || same_hash(key, wanted);
}

static void sync_apply(SdkNode node, const SyncState *scan, bool had_choice) {
    bool had_time = palette_flag(node, pal_flag_rows_time);
    bool changed = !had_time || scan->hash != sdk_word(node, pal_word_rows_hash) || scan->valid != sdk_word(node, pal_word_valid_count);
    if (changed) {
        (void)sdk_set_word(node, pal_word_rows_at, sdk_now_ms());
        palette_set_flag(node, pal_flag_rows_time, true);
        palette_set_flag(node, pal_flag_waiting, false);
        palette_set_flag(node, pal_flag_reveal, true);
    }
    if (!scan->has_first) {
        palette_set_flag(node, pal_flag_chosen, false);
    } else if (!had_choice || !scan->found) {
        keep_choice(node, scan->first);
        palette_set_flag(node, pal_flag_reveal, true);
    }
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
    SyncState scan = {fnv_basis, 0, 0, {0, 0}, {0, 0}, false, false};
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
    PaletteHash wanted = chosen_key(node);
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, out)) {
        if (!out->is_heading && same_hash(palette_field_hash(node, out->raw, "key"), wanted)) {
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
            keep_choice(node, palette_field_hash(node, item.raw, "key"));
            palette_set_flag(node, pal_flag_reveal, true);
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

static uint32_t reveal_scroll(SdkNode node, const PaletteLayout *layout, uint32_t chosen_line, bool grouped) {
    uint32_t scroll = sdk_word(node, pal_word_scroll);
    uint32_t lines = sdk_word(node, pal_word_line_count);
    scroll = lines > 0 && scroll < lines ? scroll : 0;
    uint32_t want = grouped && chosen_line > 0 ? chosen_line - 1 : chosen_line;
    if (want < scroll) {
        return want;
    }
    uint32_t bottom = line_bottom(node, layout, chosen_line);
    uint32_t need = bottom > layout->body_h ? bottom - layout->body_h : 0;
    uint32_t top = 0;
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item) && item.line < chosen_line) {
        if (top >= need) {
            return palette_more(scroll, item.line);
        }
        top += line_height(layout, item.is_heading);
    }
    return palette_more(scroll, chosen_line);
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
    uint32_t rel_y = sdk_top(where);
    if (rel_y < body_top || rel_y >= body_top + layout->body_h) {
        return false;
    }
    uint32_t start = sdk_word(node, pal_word_scroll);
    uint32_t used = body_top;
    uint32_t drawn = 0;
    PaletteIter iter;
    PaletteItem item;
    palette_iter_start(node, &iter);
    while (palette_iter_next(node, &iter, &item) && drawn < palette_max_drawn) {
        if (item.line < start) {
            continue;
        }
        uint32_t tall = line_height(layout, item.is_heading);
        if (used + tall > body_top + layout->body_h) {
            return false;
        }
        if (rel_y < used + tall) {
            *out = item;
            return true;
        }
        used += tall;
        drawn += item.is_heading ? 0 : 1;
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

bool palette_can_take(SdkNode node) {
    if (!palette_flag(node, pal_flag_rows_time)) {
        return false;
    }
    return (uint32_t)(sdk_now_ms() - sdk_word(node, pal_word_rows_at)) >= palette_guard_ms;
}

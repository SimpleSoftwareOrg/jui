#include "parts.h"
#include "rt/conv.h"

enum {
    table_share_cap = 64,
    table_default_min_width = 48,
    share_bits = 8,
    share_bytes = table_share_cap / share_bits,
    weight_scale = 100,
    weight_cap = 100000,
    priority_most = 9,
    more_word = 1
};

static const char word_more[] = " more";

typedef struct {
    uint64_t identity;
    uint32_t revision;
    uint32_t room;
    uint32_t hidden_count;
    uint32_t more_left;
    uint32_t more_width;
    uint16_t widths[table_share_cap];
    uint8_t hidden[share_bytes];
    uint8_t active;
    uint8_t count;
    uint8_t probed;
    uint8_t has_line2;
    uint8_t fits;
} Shares;

typedef struct {
    SdkNode grid;
    uint32_t count;
    uint32_t left;
    uint64_t weight_sum;
    uint8_t locked[share_bytes];
} ShareRun;

static Shares shares;

static bool is_bit(const uint8_t *bits, uint32_t index) {
    return (bits[index / share_bits] >> (index % share_bits) & 1) != 0;
}

static void set_bit(uint8_t *bits, uint32_t index) {
    bits[index / share_bits] |= (1u << (index % share_bits)) & UINT8_MAX;
}

static void clear_bits(uint8_t *bits) {
    for (uint32_t i = 0; i < share_bytes; i++) {
        bits[i] = 0;
    }
}

static uint16_t clamped_width(uint32_t width) {
    return conv_at_most_u16(width);
}

static uint32_t fixed_width(SdkNode column) {
    uint32_t resized = table_resized_width(column);
    if (resized > 0) {
        return resized;
    }
    int32_t width = sdk_number(column, table_data_column_width);
    return width > 0 ? (uint32_t)width : 0;
}

static uint32_t column_min_width(SdkNode column) {
    int32_t min_w = sdk_number(column, table_data_column_min_width);
    return min_w > 0 ? (uint32_t)min_w : table_default_min_width;
}

static uint32_t column_weight(SdkNode column) {
    int32_t scaled = sdk_number_scaled(column, sdk_slot_weight, weight_scale);
    return scaled > 0 ? table_less((uint32_t)scaled, weight_cap) : 0;
}

static uint32_t effective_weight(SdkNode column) {
    uint32_t weight = column_weight(column);
    return weight > 0 ? weight : weight_scale;
}

static uint32_t column_priority(SdkNode column) {
    int32_t priority = sdk_number(column, table_data_column_priority);
    return priority > 0 ? table_less((uint32_t)priority, priority_most) : 0;
}

static uint32_t needed_width(SdkNode column) {
    uint32_t fixed = fixed_width(column);
    return fixed > 0 ? fixed : column_min_width(column);
}

static bool grid_uses_shares(SdkNode grid, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        SdkNode col = sdk_child(grid, i);
        if (column_weight(col) > 0 || sdk_number(col, table_data_column_min_width) > 0 || column_priority(col) > 0) {
            return true;
        }
    }
    return false;
}

static bool grid_uses_priority(SdkNode grid, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (column_priority(sdk_child(grid, i)) > 0) {
            return true;
        }
    }
    return false;
}

static void write_more_text(uint32_t count) {
    sdk_scratch_clear();
    table_speak_number(count);
    table_speak_bytes(word_more, sizeof word_more - 1);
}

static uint32_t measure_more(SdkNode grid, uint32_t count) {
    if (count == 0) {
        return 0;
    }
    write_more_text(count);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    return sdk_width(sdk_text_size(grid, sdk_ref_scratch, sdk_style_strong, 0)) + padding * table_halves;
}

static uint32_t visible_needed(SdkNode grid, uint32_t count, const uint8_t *hidden, uint32_t *shown) {
    uint32_t total = 0;
    uint32_t count_shown = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (!is_bit(hidden, i)) {
            total += needed_width(sdk_child(grid, i));
            count_shown++;
        }
    }
    *shown = count_shown;
    return total;
}

static uint32_t pick_lowest_priority(SdkNode grid, uint32_t count, const uint8_t *hidden) {
    uint32_t victim = count;
    uint32_t worst = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (is_bit(hidden, i)) {
            continue;
        }
        uint32_t priority = column_priority(sdk_child(grid, i));
        if (priority > 0 && priority >= worst) {
            worst = priority;
            victim = i;
        }
    }
    return victim;
}

static void drop_until_fit(SdkNode grid, uint32_t count, uint32_t room, uint32_t shown) {
    uint32_t lead = table_lead_width(grid);
    uint32_t hidden_count = 0;
    while (shown > 1) {
        uint32_t need = lead + visible_needed(grid, count, shares.hidden, &shown);
        if (need + measure_more(grid, hidden_count) <= room || shown <= 1) {
            break;
        }
        uint32_t victim = pick_lowest_priority(grid, count, shares.hidden);
        if (victim >= count) {
            break;
        }
        set_bit(shares.hidden, victim);
        hidden_count++;
        shown--;
    }
    shares.hidden_count = hidden_count;
    shares.more_width = measure_more(grid, hidden_count);
}

static void hide_by_priority(SdkNode grid, uint32_t count, uint32_t room) {
    uint32_t shown = 0;
    uint32_t all_need = table_lead_width(grid) + visible_needed(grid, count, shares.hidden, &shown);
    if (all_need <= room) {
        shares.fits = 1;
        return;
    }
    if (grid_uses_priority(grid, count) && sdk_word(grid, 0) == 0 && room < sdk_pack_mask) {
        drop_until_fit(grid, count, room, shown);
    }
}

static uint32_t pick_remainder(const ShareRun *run, const uint8_t *bumped) {
    uint32_t best = run->count;
    uint64_t best_rem = 0;
    for (uint32_t i = 0; i < run->count; i++) {
        if (is_bit(run->locked, i) || is_bit(bumped, i)) {
            continue;
        }
        uint64_t rem = ((uint64_t)run->left * effective_weight(sdk_child(run->grid, i))) % run->weight_sum;
        if (best == run->count || rem > best_rem) {
            best = i;
            best_rem = rem;
        }
    }
    return best;
}

static void distribute_exact(const ShareRun *run) {
    uint32_t used = 0;
    for (uint32_t i = 0; i < run->count; i++) {
        if (!is_bit(run->locked, i)) {
            uint64_t weight = effective_weight(sdk_child(run->grid, i));
            uint64_t share = (uint64_t)run->left * weight / run->weight_sum;
            shares.widths[i] = (share < UINT16_MAX ? share : UINT16_MAX) & UINT16_MAX;
            used += shares.widths[i];
        }
    }
    uint8_t bumped[share_bytes] = {0};
    for (uint32_t spare = run->left > used ? run->left - used : 0; spare > 0; spare--) {
        uint32_t best = pick_remainder(run, bumped);
        if (best >= run->count) {
            break;
        }
        shares.widths[best]++;
        set_bit(bumped, best);
    }
}

static uint64_t unlocked_weight_sum(const ShareRun *run) {
    uint64_t total = 0;
    for (uint32_t i = 0; i < run->count; i++) {
        if (!is_bit(run->locked, i)) {
            total += effective_weight(sdk_child(run->grid, i));
        }
    }
    return total;
}

static uint32_t lock_worst_min(const ShareRun *run) {
    uint32_t worst = run->count;
    uint64_t worst_min = 0;
    uint64_t worst_weight = 1;
    for (uint32_t i = 0; i < run->count; i++) {
        if (is_bit(run->locked, i)) {
            continue;
        }
        SdkNode col = sdk_child(run->grid, i);
        uint32_t min_w = column_min_width(col);
        uint32_t weight = effective_weight(col);
        bool below = (uint64_t)run->left * weight < (uint64_t)min_w * run->weight_sum;
        if (below && (worst == run->count || (uint64_t)min_w * worst_weight > worst_min * weight)) {
            worst = i;
            worst_min = min_w;
            worst_weight = weight;
        }
    }
    return worst;
}

static uint32_t seed_fixed(ShareRun *run, uint32_t available) {
    uint32_t fixed_sum = 0;
    for (uint32_t i = 0; i < run->count; i++) {
        if (is_bit(shares.hidden, i)) {
            shares.widths[i] = 0;
            set_bit(run->locked, i);
            continue;
        }
        SdkNode col = sdk_child(run->grid, i);
        uint32_t fixed = fixed_width(col);
        if (fixed > 0 || available >= sdk_pack_mask) {
            shares.widths[i] = clamped_width(fixed > 0 ? fixed : column_min_width(col));
            set_bit(run->locked, i);
            fixed_sum += fixed > 0 ? shares.widths[i] : 0;
        }
    }
    return fixed_sum;
}

static void assign_shares(SdkNode grid, uint32_t count, uint32_t available) {
    ShareRun run = {grid, count, 0, 0, {0}};
    uint32_t fixed_sum = seed_fixed(&run, available);
    run.left = available > fixed_sum ? available - fixed_sum : 0;
    while (true) {
        run.weight_sum = unlocked_weight_sum(&run);
        if (run.weight_sum == 0) {
            return;
        }
        uint32_t worst = lock_worst_min(&run);
        if (worst == run.count) {
            distribute_exact(&run);
            return;
        }
        uint32_t min_w = column_min_width(sdk_child(grid, worst));
        shares.widths[worst] = clamped_width(min_w);
        set_bit(run.locked, worst);
        run.left = run.left > min_w ? run.left - min_w : 0;
    }
}

static bool grid_has_line2(SdkNode grid, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        SdkNode col = sdk_child(grid, i);
        uint32_t type = table_type(col);
        bool text_like = type != table_data_column_type_number && type != table_data_column_type_money && type != table_data_column_type_boolean;
        if (text_like && sdk_text_length(col, table_data_column_line2) > 0) {
            return true;
        }
    }
    return false;
}

static bool probe_grid(SdkNode grid, uint32_t count) {
    uint64_t identity = sdk_identity(grid);
    uint32_t revision = sdk_content_revision();
    if (shares.probed != 0 && shares.identity == identity && shares.revision == revision && shares.count == count) {
        return shares.active != 0;
    }
    shares.identity = identity;
    shares.revision = revision;
    shares.count = conv_at_most_u8(table_less(count, table_share_cap));
    shares.probed = 1;
    shares.has_line2 = grid_has_line2(grid, count) ? 1 : 0;
    shares.active = (count > 0 && count <= table_share_cap && grid_uses_shares(grid, count)) ? 1 : 0;
    shares.hidden_count = 0;
    shares.more_width = 0;
    return shares.active != 0;
}

bool table_share_columns(SdkNode grid, uint32_t room) {
    uint32_t count = sdk_child_count(grid);
    if (!probe_grid(grid, count)) {
        return false;
    }
    shares.room = room;
    shares.hidden_count = 0;
    shares.more_left = room;
    shares.more_width = 0;
    shares.fits = 0;
    clear_bits(shares.hidden);
    hide_by_priority(grid, count, room);
    uint32_t taken = table_lead_width(grid) + shares.more_width;
    uint32_t available = room < sdk_pack_mask ? (room > taken ? room - taken : 0) : room;
    assign_shares(grid, count, available);
    shares.more_left = room > shares.more_width ? room - shares.more_width : 0;
    return true;
}

static bool shares_match(SdkNode grid) {
    return shares.active != 0 && shares.identity == sdk_identity(grid);
}

static uint32_t child_index(SdkNode grid, SdkNode column) {
    uint32_t count = sdk_child_count(grid);
    for (uint32_t i = 0; i < count; i++) {
        if (sdk_child(grid, i) == column) {
            return i;
        }
    }
    return count;
}

bool table_shared_width(SdkNode column, uint32_t *width) {
    if (shares.active == 0) {
        return false;
    }
    SdkNode grid = sdk_parent(column);
    if (grid == sdk_node_none || !shares_match(grid)) {
        return false;
    }
    uint32_t index = child_index(grid, column);
    if (index >= shares.count) {
        return false;
    }
    *width = shares.widths[index];
    return true;
}

bool table_column_hidden(SdkNode grid, uint32_t index) {
    return shares.active != 0 && index < shares.count && shares.identity == sdk_identity(grid) && is_bit(shares.hidden, index);
}

uint32_t table_more_width(SdkNode grid) {
    return shares.active != 0 && shares.hidden_count > 0 && shares.identity == sdk_identity(grid) ? shares.more_width : 0;
}

bool table_on_more(SdkNode grid, SdkPoint point) {
    return shares.active != 0 && shares.hidden_count > 0 && shares.identity == sdk_identity(grid)
        && sdk_left(point) >= shares.more_left && sdk_top(point) < table_row_height();
}

void table_toggle_expanded(SdkNode grid) {
    (void)sdk_set_word(grid, 0, more_word);
}

void table_end_expanded(SdkNode grid) {
    if (shares.active != 0 && shares.identity == sdk_identity(grid) && shares.fits != 0 && sdk_word(grid, 0) != 0) {
        (void)sdk_set_word(grid, 0, 0);
    }
}

static uint32_t more_states(SdkNode grid, uint32_t height) {
    SdkPoint where = sdk_hover_point(grid);
    if (where == sdk_hover_none || sdk_top(where) >= height || sdk_left(where) < shares.more_left) {
        return 0;
    }
    sdk_hover_takes(grid, 1);
    return sdk_variant_hover;
}

static void paint_more_label(SdkNode grid, SdkPoint corner, SdkSize box) {
    write_more_text(shares.hidden_count);
    uint32_t width = sdk_width(box);
    uint32_t text_left = sdk_left(corner) + table_centered(width, sdk_width(sdk_text_size(grid, sdk_ref_scratch, sdk_style_strong, 0)));
    uint32_t text_top = sdk_top(corner) + table_centered(sdk_height(box), sdk_token(sdk_token_line_height_body));
    sdk_text_draw_width(grid, sdk_ref_scratch, sdk_point(text_left, text_top),
                        sdk_style_strong | sdk_text_one_line | width << sdk_text_width_shift);
    uint32_t entry = sdk_a11y_row(grid, UINT32_MAX, 1, sdk_role_button);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, corner, box);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

void table_paint_more(SdkNode grid, SdkPoint point, SdkSize size) {
    if (shares.active == 0 || shares.hidden_count == 0 || shares.identity != sdk_identity(grid)) {
        return;
    }
    uint32_t width = table_less(shares.more_width, sdk_width(size) > shares.more_left ? sdk_width(size) - shares.more_left : 0);
    uint32_t height = table_row_height();
    SdkPoint corner = sdk_point(sdk_left(point) + shares.more_left, sdk_top(point));
    SdkSize box = sdk_size(width, height);
    sdk_rect(corner, box, sdk_box_button_borderless | more_states(grid, height) << sdk_variant_shift);
    sdk_rect(corner, sdk_size(sdk_token(sdk_token_divider_thickness), height), sdk_box_divider);
    paint_more_label(grid, corner, box);
}

bool table_has_line2(SdkNode grid) {
    uint64_t identity = sdk_identity(grid);
    uint32_t revision = sdk_content_revision();
    uint32_t count = sdk_child_count(grid);
    return shares.probed != 0 && shares.identity == identity && shares.revision == revision && shares.count == count
        ? shares.has_line2 != 0
        : grid_has_line2(grid, count);
}

uint32_t table_body_height(SdkNode grid) {
    if (!table_has_line2(grid)) {
        return table_row_height();
    }
    return table_more(table_row_height(), sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_line_height_caption));
}

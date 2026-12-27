#include "parts.h"

enum {
    default_page_size = 10,
    pager_slots = 7,
    pager_ends = 5,
    pager_turns = 2,
    icon_back = 2,
    icon_forward = 3,
    icon_gap = 28,
    icon_down = 59,
    changer_total = 50,
    changer_cells = 2,
    size_choices = 4,
    count_shift = 16,
    wide_half = 32,
    high_bit_shift = 31,
    small_count = 0x7FFF
};

static const uint32_t fnv_prime = 16777619u;
static const uint32_t high_bit = 1u << high_bit_shift;

static const uint64_t pager_gap = UINT64_MAX;
static const uint8_t sizes[size_choices] = {10, 20, 50, 100};
static const char pager_name[] = "Pagination";
static const char word_page[] = "Page ";
static const char word_of[] = " of ";
static const char word_per_page[] = ", per page ";
static const char no_size[] = "\xE2\x80\x93";

typedef struct {
    uint32_t cell;
    uint32_t slots;
    uint32_t changer;
    bool wrapped;
} PagerLayout;

typedef struct {
    SdkPoint point;
    SdkSize size;
} PagerBox;

static uint64_t lesser(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

static uint64_t counted(SdkNode node, uint32_t slot) {
    int64_t number = sdk_number_wide(node, slot);
    return number > 0 ? (uint64_t)number : 0;
}

static uint64_t page_size(SdkNode node) {
    uint64_t size = counted(node, table_data_pager_page_size);
    return size > 0 ? size : default_page_size;
}

static void speak_size(SdkNode node) {
    uint32_t room = table_text_cap;
    if (sdk_number(node, table_data_pager_page_size) > 0) {
        table_speak_slot(node, sdk_figure(node, table_data_pager_page_size, 0, 0), &room);
    } else {
        table_speak_bytes(no_size, sizeof no_size - 1);
    }
}

static SdkSize size_label(SdkNode node) {
    sdk_scratch_clear();
    speak_size(node);
    return sdk_text_size(node, sdk_ref_scratch, sdk_style_body, sdk_pack_mask);
}

static uint64_t page_count(SdkNode node) {
    uint64_t rows = counted(node, table_data_pager_total);
    return rows > 0 ? (rows - 1) / page_size(node) + 1 : 1;
}

static uint64_t current_page(SdkNode node) {
    return lesser(counted(node, table_data_pager_page), page_count(node) - 1);
}

static bool changer(SdkNode node) {
    return sdk_number(node, table_data_pager_total) > changer_total && sdk_writes(node, table_data_pager_page_size) != 0;
}

static uint32_t changer_width(SdkNode node) {
    if (!changer(node)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t widest = sdk_width(sdk_value_size((int32_t)sizes[size_choices - 1], 0, sdk_style_body));
    uint32_t label = table_more(sdk_width(size_label(node)), widest);
    uint32_t content = padding + label + sdk_token(sdk_token_icon_size) + padding / table_halves;
    return table_more(table_row_height() * changer_cells, content);
}

static uint32_t slot_count(SdkNode node) {
    return lesser(page_count(node), pager_slots) & sdk_pack_mask;
}

static uint64_t window_start(uint64_t current, uint32_t slots, uint64_t count) {
    uint32_t near = slots / table_halves;
    return lesser(current > near ? current - near : 0, count - slots);
}

static uint64_t slot_page(SdkNode node, uint32_t slot, uint32_t slots) {
    uint64_t count = page_count(node);
    uint64_t current = current_page(node);
    if (count <= slots) {
        return slot;
    }
    if (slots < pager_ends) {
        return window_start(current, slots, count) + slot;
    }
    if (slot == 0) {
        return 0;
    }
    if (slot == slots - 1) {
        return count - 1;
    }
    uint32_t near = slots / table_halves;
    uint64_t page = lesser(current > near ? current : near, count + near - slots) + slot - near;
    bool gap = (slot == 1 && page > 1) || (slot == slots - table_halves && page + table_halves < count);
    return gap ? pager_gap : page;
}

static uint32_t cell_size(void) {
    return table_row_height();
}

static uint32_t page_width(SdkNode node) {
    uint32_t label = sdk_width(sdk_value_size((int64_t)page_count(node), 0, sdk_style_strong));
    return table_more(cell_size(), label + sdk_token(sdk_token_gap));
}

static PagerLayout layout_of(SdkNode node, uint32_t width) {
    uint32_t side = page_width(node);
    uint32_t change = table_less(changer_width(node), width);
    uint32_t beside = (width - change) / side;
    bool wrapped = change > 0 && beside <= pager_turns;
    uint32_t fit = wrapped ? width / side : beside;
    uint32_t slots = table_less(slot_count(node), table_more(fit, pager_turns + 1) - pager_turns);
    PagerLayout layout = {table_less(side, width / (slots + pager_turns)), slots, change, wrapped};
    return layout;
}

static uint32_t box_count(const PagerLayout *layout) {
    return layout->slots + pager_turns + (layout->changer > 0 ? 1 : 0);
}

static PagerBox box_of(const PagerLayout *layout, uint32_t index) {
    bool changing = index == layout->slots + pager_turns;
    uint32_t side = cell_size();
    uint32_t left = changing && layout->wrapped ? 0 : layout->cell * index;
    uint32_t top = changing && layout->wrapped ? side : 0;
    PagerBox box = {sdk_point(left, top), sdk_size(changing ? layout->changer : layout->cell, side)};
    return box;
}

static uint32_t box_at(const PagerLayout *layout, SdkPoint where) {
    for (uint32_t index = 0; index < box_count(layout); index++) {
        PagerBox box = box_of(layout, index);
        bool across = sdk_left(where) >= sdk_left(box.point) && sdk_left(where) < sdk_left(box.point) + sdk_width(box.size);
        bool down = sdk_top(where) >= sdk_top(box.point) && sdk_top(where) < sdk_top(box.point) + sdk_height(box.size);
        if (across && down) {
            return index + 1;
        }
    }
    return 0;
}

SdkSize table_pager_measure(SdkNode node, SdkSize max) {
    PagerLayout layout = layout_of(node, table_fill(max, sdk_pack_mask));
    uint32_t turning = layout.cell * (layout.slots + pager_turns);
    uint32_t width = layout.wrapped ? table_more(turning, layout.changer) : turning + layout.changer;
    return sdk_size(width, cell_size() * (layout.wrapped ? table_halves : 1));
}

static SdkPoint moved(SdkPoint point, SdkPoint offset) {
    return sdk_point(sdk_left(point) + sdk_left(offset), sdk_top(point) + sdk_top(offset));
}

static SdkPoint centred(SdkPoint point, SdkSize outer, SdkSize inner) {
    return sdk_point(sdk_left(point) + table_centered(sdk_width(outer), sdk_width(inner)),
                     sdk_top(point) + table_centered(sdk_height(outer), sdk_height(inner)));
}

static void paint_page(SdkNode node, PagerBox box, uint64_t page) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    if (page == pager_gap) {
        SdkSize mark = sdk_size(icon, icon);
        sdk_icon(centred(box.point, box.size, mark), mark, icon_gap, sdk_style_caption);
        return;
    }
    bool current = page == current_page(node);
    if (current) {
        sdk_rect(box.point, box.size, sdk_box_page);
    }
    uint32_t style = current ? sdk_style_page : sdk_style_body;
    SdkSize label = sdk_value_size((int64_t)(page + 1), 0, style);
    sdk_value_draw((int64_t)(page + 1), 0, centred(box.point, box.size, label), style);
}

static void paint_turn(PagerBox box, uint32_t icon_id, bool enabled) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkSize mark = sdk_size(icon, icon);
    sdk_icon(centred(box.point, box.size, mark), mark, icon_id, enabled ? sdk_style_body : sdk_style_placeholder);
}

static void paint_changer(SdkNode node, PagerBox box) {
    uint32_t height = sdk_height(box.size);
    uint32_t width = sdk_width(box.size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint point = box.point;
    uint32_t top = sdk_top(point) + table_centered(height, sdk_height(size_label(node)));
    sdk_rect(sdk_point(sdk_left(point) + padding / table_halves, sdk_top(point)), sdk_size(width - padding, height), sdk_box_field);
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(point) + padding, top), sdk_style_body | sdk_text_one_line | sdk_text_uncut);
    SdkPoint arrow = sdk_point(sdk_left(point) + width - padding / table_halves - icon, sdk_top(point) + table_centered(height, icon));
    sdk_icon(arrow, sdk_size(icon, icon), icon_down, sdk_style_body);
}

static PagerBox placed_box(const PagerLayout *layout, uint32_t index, SdkPoint origin) {
    PagerBox box = box_of(layout, index);
    box.point = moved(origin, box.point);
    return box;
}

static bool part_takes(SdkNode node, const PagerLayout *layout, uint32_t box) {
    if (sdk_writes(node, table_data_pager_page) == 0) {
        return false;
    }
    if (box == 1) {
        return current_page(node) > 0;
    }
    if (box == layout->slots + pager_turns) {
        return current_page(node) + 1 < page_count(node);
    }
    if (box > layout->slots + pager_turns) {
        return true;
    }
    uint64_t page = box > 0 ? slot_page(node, box - pager_turns, layout->slots) : pager_gap;
    return page != pager_gap && page != current_page(node);
}

static uint32_t pointed_box(SdkNode node, const PagerLayout *layout) {
    SdkPoint where = sdk_hover_point(node);
    if (where == sdk_hover_none) {
        return 0;
    }
    uint32_t box = box_at(layout, where);
    bool takes = part_takes(node, layout, box);
    sdk_hover_takes(node, takes ? 1 : 0);
    box = sdk_state(node) != 0 && sdk_state(node) != box ? 0 : box;
    return takes ? box : 0;
}

static void paint_back(SdkNode node, const PagerLayout *layout, SdkPoint point, SdkSize size) {
    uint32_t pointed = pointed_box(node, layout);
    uint32_t states = table_states(node);
    uint32_t resting = pointed > 0 ? states & sdk_variant_focused : states & ~(uint32_t)sdk_variant_hover;
    if (pointed == 0 || resting != 0) {
        sdk_rect(point, size, sdk_box_button_borderless | resting << sdk_variant_shift);
    }
    if (pointed > 0) {
        PagerBox box = placed_box(layout, pointed - 1, point);
        sdk_rect(box.point, box.size, sdk_box_button_borderless | states << sdk_variant_shift);
    }
}

static void speak_value(SdkNode node) {
    sdk_scratch_clear();
    table_speak_bytes(word_page, sizeof word_page - 1);
    table_speak_number(current_page(node) + 1);
    table_speak_bytes(word_of, sizeof word_of - 1);
    table_speak_number(page_count(node));
    if (changer(node)) {
        table_speak_bytes(word_per_page, sizeof word_per_page - 1);
        speak_size(node);
    }
}

static void expose(SdkNode node) {
    (void)sdk_figure(node, table_data_pager_total, 0, 0);
    if (sdk_number(node, table_data_pager_page_size) <= 0 && sdk_text_length(node, table_data_pager_page_size) > 0) {
        sdk_unshown(node);
    }
    sdk_scratch_clear();
    table_speak_bytes(pager_name, sizeof pager_name - 1);
    sdk_a11y(node, sdk_role_group, sdk_ref_scratch);
    speak_value(node);
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

void table_pager_paint(SdkNode node, SdkPoint point, SdkSize size) {
    PagerLayout layout = layout_of(node, sdk_width(size));
    uint32_t next = layout.slots + 1;
    paint_back(node, &layout, point, size);
    paint_turn(placed_box(&layout, 0, point), icon_back, part_takes(node, &layout, 1));
    for (uint32_t slot = 0; slot < layout.slots; slot++) {
        paint_page(node, placed_box(&layout, slot + 1, point), slot_page(node, slot, layout.slots));
    }
    paint_turn(placed_box(&layout, next, point), icon_forward, part_takes(node, &layout, next + 1));
    if (layout.changer > 0) {
        paint_changer(node, placed_box(&layout, next + 1, point));
    }
    sdk_focus(node, point, size);
    expose(node);
}

static void write_view(SdkNode node, int32_t size, int64_t page) {
    sdk_history_quiet(node);
    sdk_write_number(node, table_data_pager_page_size, size);
    sdk_history_quiet(node);
    sdk_write_wide(node, table_data_pager_page, page);
}

static uint32_t go_to(SdkNode node, uint64_t page) {
    int64_t before = sdk_number_wide(node, table_data_pager_page);
    uint64_t next = lesser(page, page_count(node) - 1);
    if (next != current_page(node)) {
        sdk_history_quiet(node);
        sdk_write_wide(node, table_data_pager_page, (int64_t)next);
        if (sdk_action(node, table_data_pager_action) == 0) {
            sdk_history_quiet(node);
            sdk_write_wide(node, table_data_pager_page, before);
        }
    }
    return 1;
}

static uint32_t next_size(uint64_t size, bool larger) {
    uint32_t pick = larger ? sizes[0] : sizes[size_choices - 1];
    for (uint32_t i = 0; i < size_choices; i++) {
        uint32_t choice = sizes[larger ? size_choices - 1 - i : i];
        bool beyond = larger ? choice > size : choice < size;
        pick = beyond ? choice : pick;
    }
    return pick;
}

static uint32_t resized(SdkNode node, bool larger) {
    int32_t old_size = sdk_number(node, table_data_pager_page_size);
    int64_t old_page = sdk_number_wide(node, table_data_pager_page);
    uint32_t next = next_size(page_size(node), larger);
    uint64_t first = current_page(node) * page_size(node);
    write_view(node, (int32_t)next, (int64_t)(first / next));
    if (sdk_action(node, table_data_pager_action) == 0) {
        write_view(node, old_size, old_page);
    }
    return 1;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    uint64_t page = current_page(node);
    switch (key) {
    case sdk_key_left: return go_to(node, page > 0 ? page - 1 : 0);
    case sdk_key_right: return go_to(node, page + 1);
    case sdk_key_home: return go_to(node, 0);
    case sdk_key_end: return go_to(node, page_count(node) - 1);
    case sdk_key_up: return changer(node) ? resized(node, false) : 0;
    case sdk_key_down: return changer(node) ? resized(node, true) : 0;
    default: return 0;
    }
}

static uint32_t pressed_at(SdkNode node, uint32_t index) {
    PagerLayout layout = layout_of(node, sdk_width(sdk_child_size(node)));
    if (index == 0) {
        return keyed(node, sdk_key_left);
    }
    if (index == layout.slots + 1) {
        return keyed(node, sdk_key_right);
    }
    if (index > layout.slots) {
        return resized(node, true);
    }
    uint64_t page = slot_page(node, index - 1, layout.slots);
    return page == pager_gap ? 1 : go_to(node, page);
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t box = sdk_state(node);
    sdk_set_state(node, 0);
    return inside != 0 && box > 0 ? pressed_at(node, box - 1) : 1;
}

static uint32_t mix_part(uint32_t hash, uint64_t value) {
    uint32_t high = (value >> wide_half) & UINT32_MAX;
    uint32_t low = value & UINT32_MAX;
    hash = (hash ^ high) * fnv_prime;
    return (hash ^ low) * fnv_prime;
}

static uint32_t parts_word(SdkNode node) {
    uint64_t count = page_count(node);
    uint64_t page = current_page(node);
    if (count <= small_count) {
        uint32_t low_count = count & UINT32_MAX;
        uint32_t low_page = page & UINT32_MAX;
        return low_count << count_shift | low_page;
    }
    return mix_part(mix_part(table_hash_basis, count), page) | high_bit;
}

uint32_t table_pager_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_parts) {
        return parts_word(node);
    }
    if (kind == sdk_event_key) {
        return keyed(node, argument);
    }
    if (kind == sdk_event_press || kind == sdk_event_part) {
        PagerLayout layout = layout_of(node, sdk_width(sdk_child_size(node)));
        uint32_t box = box_at(&layout, argument);
        if (kind == sdk_event_part) {
            return box;
        }
        sdk_set_state(node, box);
        return 1;
    }
    return kind == sdk_event_release ? released(node, argument) : 0;
}

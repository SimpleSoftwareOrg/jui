#include "core.h"

#include "dispatch.h"
#include "sdk_abi.h"

enum {
    core_text_cap = 16384,
    core_data_cap = 8192,
    core_type_column = 0,
    basic_type_text = 0,
    basic_type_button = 1,
    basic_type_row = 2,
    chart_type_bar = 0,
    placeholder_width = 160,
    placeholder_height = 32,
    chart_extent = 96,
    row_children = 3
};

typedef struct {
    uint8_t slot[core_node_cap];
    uint8_t type[core_node_cap];
    uint8_t placed[core_node_cap];
    uint16_t first_child[core_node_cap];
    uint16_t child_count[core_node_cap];
    uint16_t data_first[core_node_cap];
    uint16_t data_count[core_node_cap];
    uint16_t text_offset[core_node_cap][sdk_text_slots];
    uint8_t text_length[core_node_cap][sdk_text_slots];
    int32_t numbers[core_node_cap][sdk_number_slots];
    SdkSize size[core_node_cap];
    SdkPoint point[core_node_cap];
} NodeTable;

static NodeTable nodes;
static char text_arena[core_text_cap];
static int32_t data_arena[core_data_cap];
static uint32_t node_count;
static uint32_t text_used;
static uint32_t data_used;
static uint32_t level_first[core_level_cap + 1];
static uint32_t level_count;
static uint32_t placeholder_count;
static uint32_t call_count;

static const uint32_t catalog_hashes[core_slot_cap] = {catalog_hash_basic, catalog_hash_chart, 0, 0};

uint32_t core_node_count(void) {
    return node_count;
}

uint32_t core_node_slot(SdkNode node) {
    return node < node_count ? nodes.slot[node] : core_slot_own;
}

uint32_t core_node_type(SdkNode node) {
    return node < node_count ? nodes.type[node] : 0;
}

uint32_t core_node_placed(SdkNode node) {
    return node < node_count ? nodes.placed[node] : 0;
}

SdkPoint core_node_point(SdkNode node) {
    return node < node_count ? nodes.point[node] : 0;
}

SdkSize core_node_size(SdkNode node) {
    return node < node_count ? nodes.size[node] : 0;
}

void core_node_set_size(SdkNode node, SdkSize size) {
    if (node < node_count) {
        nodes.size[node] = size;
    }
}

uint32_t core_catalog_hash(uint32_t slot) {
    return slot < core_slot_cap ? catalog_hashes[slot] : 0;
}

void core_count_call(void) {
    call_count++;
}

uint32_t sdk_child_count(SdkNode node) {
    return node < node_count ? nodes.child_count[node] : 0;
}

SdkNode sdk_child(SdkNode node, uint32_t index) {
    return node < node_count && index < nodes.child_count[node] ? (SdkNode)nodes.first_child[node] + index : core_node_cap;
}

SdkSize sdk_child_size(SdkNode child) {
    return core_node_size(child);
}

void sdk_place(SdkNode child, SdkPoint point, SdkSize size) {
    if (child < node_count) {
        nodes.point[child] = point;
        nodes.size[child] = size;
        nodes.placed[child] = 1;
    }
}

int32_t sdk_number(SdkNode node, uint32_t slot) {
    return node < node_count && slot < sdk_number_slots ? nodes.numbers[node][slot] : 0;
}

uint32_t sdk_data_count(SdkNode node) {
    return node < node_count ? nodes.data_count[node] : 0;
}

int32_t sdk_data_value(SdkNode node, uint32_t index) {
    return node < node_count && index < nodes.data_count[node] ? data_arena[nodes.data_first[node] + index] : 0;
}

uint32_t core_text(SdkNode node, uint32_t slot, const char **bytes) {
    if (node >= node_count || slot >= sdk_text_slots) {
        return 0;
    }
    *bytes = text_arena + nodes.text_offset[node][slot];
    return nodes.text_length[node][slot];
}

static uint32_t new_node(uint32_t slot, uint32_t type) {
    uint32_t node = node_count++;
    nodes.slot[node] = (uint8_t)slot;
    nodes.type[node] = (uint8_t)type;
    nodes.child_count[node] = 0;
    nodes.data_count[node] = 0;
    nodes.text_length[node][sdk_text_primary] = 0;
    nodes.text_length[node][sdk_text_secondary] = 0;
    nodes.numbers[node][sdk_number_variant] = 0;
    nodes.numbers[node][sdk_number_extent] = 0;
    return node;
}

static void put_char(char letter) {
    if (text_used < core_text_cap) {
        text_arena[text_used++] = letter;
    }
}

static void put_word(const char *word) {
    for (uint32_t i = 0; word[i] != 0; i++) {
        put_char(word[i]);
    }
}

static void put_number(uint32_t value) {
    put_char((char)('0' + value / 10 % 10));
    put_char((char)('0' + value % 10));
}

static void begin_text(uint32_t node) {
    nodes.text_offset[node][sdk_text_primary] = (uint16_t)text_used;
}

static void end_text(uint32_t node) {
    nodes.text_length[node][sdk_text_primary] = (uint8_t)(text_used - nodes.text_offset[node][sdk_text_primary]);
}

static void labelled(uint32_t node, const char *word, uint32_t number) {
    begin_text(node);
    put_word(word);
    if (number < 100) {
        put_number(number);
    }
    end_text(node);
}

static void build_row_children(uint32_t row, uint32_t index) {
    nodes.first_child[row] = (uint16_t)node_count;
    nodes.child_count[row] = row_children;
    labelled(new_node(core_package_basic, basic_type_text), "Item ", index);
    uint32_t button = new_node(core_package_basic, basic_type_button);
    labelled(button, "Add", 100);
    nodes.numbers[button][sdk_number_variant] = index % 3 == 0;
    uint32_t price = new_node(core_package_basic, basic_type_text);
    labelled(price, "", index);
    put_word(".50");
    end_text(price);
    nodes.numbers[price][sdk_number_variant] = sdk_style_caption;
}

static void build_chart(uint32_t chart, uint32_t index, uint32_t bars) {
    labelled(chart, "Sales ", index);
    nodes.numbers[chart][sdk_number_extent] = chart_extent;
    nodes.data_first[chart] = (uint16_t)data_used;
    for (uint32_t i = 0; i < bars && data_used < core_data_cap; i++) {
        data_arena[data_used++] = (int32_t)((i * 37 + index * 11) % 100 + 5);
    }
    nodes.data_count[chart] = (uint16_t)(data_used - nodes.data_first[chart]);
}

static uint32_t fit_rows(uint32_t rows, uint32_t charts) {
    uint32_t room = (core_node_cap - 1 - charts) / (row_children + 1);
    return rows < room ? rows : room;
}

void core_scene(uint32_t rows, uint32_t charts, uint32_t bars) {
    node_count = text_used = data_used = 0;
    charts = charts < core_node_cap / 2 ? charts : core_node_cap / 2;
    rows = fit_rows(rows, charts);
    uint32_t root = new_node(core_slot_own, core_type_column);
    nodes.first_child[root] = 1;
    nodes.child_count[root] = (uint16_t)(rows + charts);
    for (uint32_t i = 0; i < rows; i++) {
        new_node(core_package_basic, basic_type_row);
    }
    for (uint32_t i = 0; i < charts; i++) {
        build_chart(new_node(core_package_chart, chart_type_bar), i, bars);
    }
    for (uint32_t i = 0; i < rows; i++) {
        build_row_children(1 + i, i);
    }
    level_first[0] = 0;
    level_first[1] = 1;
    level_first[2] = 1 + rows + charts;
    level_first[3] = node_count;
    level_count = 3;
}

static SdkSize column_measure(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    uint32_t width = 0;
    uint32_t height = 0;
    for (uint32_t i = 0; i < count; i++) {
        SdkSize child = sdk_child_size(sdk_child(node, i));
        height += sdk_height(child) + sdk_token(sdk_token_gap);
        width = sdk_width(child) > width ? sdk_width(child) : width;
    }
    return sdk_size(width, height);
}

static void column_paint(SdkNode node, SdkPoint point) {
    uint32_t count = sdk_child_count(node);
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        sdk_place(child, sdk_point(sdk_left(point), top), size);
        top += sdk_height(size) + sdk_token(sdk_token_gap);
    }
    sdk_a11y(node, sdk_role_group, sdk_text_primary);
}

static void measure_own(uint32_t first, uint32_t end) {
    for (uint32_t node = first; node < end; node++) {
        if (nodes.slot[node] == core_slot_own) {
            nodes.size[node] = column_measure(node);
        } else if (!dispatch_loaded(nodes.slot[node])) {
            nodes.size[node] = sdk_size(placeholder_width, placeholder_height);
        }
    }
}

static void paint_own(uint32_t first, uint32_t end) {
    for (uint32_t node = first; node < end; node++) {
        if (!nodes.placed[node]) {
            continue;
        }
        if (nodes.slot[node] == core_slot_own) {
            column_paint(node, nodes.point[node]);
        } else if (!dispatch_loaded(nodes.slot[node])) {
            sdk_rect(nodes.point[node], nodes.size[node], sdk_box_placeholder);
            placeholder_count++;
        }
    }
}

static void reset_frame(void) {
    for (uint32_t node = 0; node < node_count; node++) {
        nodes.placed[node] = 0;
    }
    placeholder_count = 0;
    call_count = 0;
    sdk_reset_frame();
}

uint32_t core_frame(void) {
    reset_frame();
    for (uint32_t level = level_count; level > 0; level--) {
        measure_own(level_first[level - 1], level_first[level]);
        dispatch_measure(level_first[level - 1], level_first[level]);
    }
    if (node_count > 0) {
        sdk_place(0, sdk_point(0, 0), nodes.size[0]);
    }
    for (uint32_t level = 0; level < level_count; level++) {
        paint_own(level_first[level], level_first[level + 1]);
        dispatch_paint(level_first[level], level_first[level + 1]);
    }
    return sdk_quads();
}

uint32_t core_frames(uint32_t count) {
    uint32_t quads = 0;
    for (uint32_t i = 0; i < count; i++) {
        quads = core_frame();
    }
    return quads;
}

uint32_t core_digest(void) {
    return sdk_digest();
}

uint32_t core_placeholders(void) {
    return placeholder_count;
}

uint32_t core_package_calls(void) {
    return call_count;
}

uint32_t core_quad_count(void) {
    return sdk_quads();
}

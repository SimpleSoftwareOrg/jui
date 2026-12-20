#include "platform/web/stub/stub_core.h"

#include <stdbool.h>
#include <string.h>

#include "platform/web/host/host.h"
#include "platform/web/stub/stub_shader.h"
#include "records/records.h"
#include "theme/theme.h"

enum {
    inbox_capacity = 65536,
    pointer_unit = 64,
    outbox_capacity = 1024,
    text_capacity = 256,
    instance_capacity = 16,
    header_bytes = 16,
    kind_hello = 1,
    kind_action = 11,
    kind_pointer = 13,
    kind_key = 14,
    kind_text = 15,
    kind_viewport = 16,
    kind_frame = 17,
    kind_preferences = 18,
    kind_a11y_action = 19,
    kind_route = 24,
    key_save = 0x110000 + 21,
    key_route = 0x110000 + 22,
    key_route_back = 0x110000 + 23,
    a11y_activate = 2,
    a11y_capacity = 1024,
    a11y_node_words = 12,
    role_group = 3,
    role_button = 2,
    role_textbox = 6,
    role_status = 10,
    flag_focusable = 256,
    flag_live_polite = 65536,
    node_root = 1,
    node_button = 2,
    node_field = 3,
    node_status = 4,
    phase_down = 1,
    phase_up = 2,
    text_commit = 1,
    key_dark = 'd',
    frame_drew = 1,
    button_left = 1,
    padding = 24,
    button_width = 160,
    button_height = 32,
    field_height = 32,
    gap = 16,
    glyph_width = 8,
    bar_height = 4,
    action_bytes = (int)sizeof(RecordsAction)
};

enum stat {
    stat_records,
    stat_hello,
    stat_pointer,
    stat_key,
    stat_text,
    stat_viewport,
    stat_frame,
    stat_last_key,
    stat_committed,
    stat_preedit,
    stat_pointer_x,
    stat_pointer_y,
    stat_buttons,
    stat_actions,
    stat_dark,
    stat_frames_drawn,
    stat_dropped,
    stat_contrast,
    stat_motion,
    stat_scale,
    stat_routes,
    stat_route_tail,
    stat_count
};

typedef struct {
    float rect[4];
    float radii[4];
    float params[4];
    float extra[4];
    float clip[4];
    uint8_t fill[4];
    uint8_t edge[4];
} Instance;

static const uint32_t accept_failed = 0x80000000u;

static uint8_t inbox[inbox_capacity];
static uint8_t outbox[outbox_capacity];
static uint32_t outbox_used;
static uint32_t stats[stat_count];
static char typed[text_capacity];
static uint32_t typed_length;
static int32_t viewport_width = 1;
static int32_t viewport_height = 1;
static uint32_t dirty = 1;
static uint32_t field_focused;
static Instance instances[instance_capacity];
static float viewport_floats[4];
static uint8_t atlas_texels[4];
static uint32_t a11y_words[a11y_capacity];
static uint32_t a11y_used;
static uint32_t a11y_dirty = 1;
static char status_text[32];

static void note(bool accepted) {
    stats[stat_dropped] += accepted ? 0 : 1;
}

static uint32_t read_u32(const uint8_t *bytes, uint32_t offset) {
    uint32_t value;
    memcpy(&value, bytes + offset, sizeof value);
    return value;
}

static int32_t read_i32(const uint8_t *bytes, uint32_t offset) {
    return (int32_t)read_u32(bytes, offset);
}

static const jui_theme_mode *current_theme(void) {
    static jui_theme_mode selected;
    jui_theme_request request = {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE, 0, 0, 100};
    request.mode = stats[stat_dark] ? JUI_THEME_MODE_DARK : JUI_THEME_MODE_LIGHT;
    request.high_contrast = stats[stat_contrast] ? 1 : 0;
    request.reduced_motion = stats[stat_motion] ? 1 : 0;
    request.text_scale_percent = stats[stat_scale] ? (uint16_t)stats[stat_scale] : 100;
    if (!jui_theme_select(&request, &selected)) {
        return NULL;
    }
    return &selected;
}

static void unpack(uint32_t colour, uint8_t *out) {
    out[0] = (uint8_t)(colour >> 24);
    out[1] = (uint8_t)(colour >> 16);
    out[2] = (uint8_t)(colour >> 8);
    out[3] = (uint8_t)colour;
}

static void box(uint32_t index, const int32_t *area, uint32_t fill, uint32_t edge) {
    Instance *item = &instances[index];
    memset(item, 0, sizeof *item);
    for (uint32_t axis = 0; axis < 4; axis++) {
        item->rect[axis] = (float)area[axis];
    }
    item->radii[0] = (float)jui_theme_metric(current_theme(), JUI_THEME_METRIC_BORDER_RADIUS);
    item->params[1] = (float)jui_theme_metric(current_theme(), JUI_THEME_METRIC_LINE_WIDTH);
    unpack(fill, item->fill);
    unpack(edge, item->edge);
}

static int32_t button_left_edge(void) {
    return padding;
}

static int32_t button_top_edge(void) {
    return padding;
}

static int inside(int32_t left, int32_t top, int32_t width, int32_t height) {
    int32_t pointer_left = (int32_t)stats[stat_pointer_x];
    int32_t pointer_top = (int32_t)stats[stat_pointer_y];
    return pointer_left >= left && pointer_top >= top && pointer_left < left + width && pointer_top < top + height;
}

static int over_button(void) {
    return inside(button_left_edge(), button_top_edge(), button_width, button_height);
}

static int over_field(void) {
    return inside(padding, padding + button_height + gap, viewport_width - 2 * padding, field_height);
}

static uint32_t button_colour(const jui_theme_mode *theme) {
    if (over_button() && (stats[stat_buttons] & button_left)) {
        return jui_theme_colour(theme, JUI_THEME_COLOUR_PRIMARY_ACTIVE);
    }
    return jui_theme_colour(theme, over_button() ? JUI_THEME_COLOUR_PRIMARY_HOVER : JUI_THEME_COLOUR_PRIMARY);
}

static uint32_t clear_colour(void) {
    uint32_t colour = jui_theme_colour(current_theme(), JUI_THEME_COLOUR_BG_LAYOUT);
    return (colour >> 24) | ((colour >> 8) & 0xff00u) | ((colour << 8) & 0xff0000u) | (colour << 24);
}

static uint32_t build(void) {
    const jui_theme_mode *theme = current_theme();
    uint32_t container = jui_theme_colour(theme, JUI_THEME_COLOUR_BG_CONTAINER);
    uint32_t border = jui_theme_colour(theme, JUI_THEME_COLOUR_BORDER);
    int32_t field_top = padding + button_height + gap;
    int32_t card[4] = {gap / 2, gap / 2, viewport_width - gap, viewport_height - gap};
    int32_t button[4] = {button_left_edge(), button_top_edge(), button_width, button_height};
    int32_t field[4] = {padding, field_top, viewport_width - 2 * padding, field_height};
    int32_t typed_bar[4] = {padding + gap / 2, field_top + field_height / 2, (int32_t)stats[stat_committed] * glyph_width, bar_height};
    int32_t preedit_bar[4] = {typed_bar[0] + typed_bar[2], field_top + field_height / 2 + bar_height, (int32_t)stats[stat_preedit] * glyph_width, 2};
    box(0, card, container, border);
    box(1, button, button_colour(theme), button_colour(theme));
    box(2, field, container, jui_theme_colour(theme, over_field() ? JUI_THEME_COLOUR_PRIMARY : JUI_THEME_COLOUR_BORDER));
    box(3, typed_bar, jui_theme_colour(theme, JUI_THEME_COLOUR_TEXT), jui_theme_colour(theme, JUI_THEME_COLOUR_TEXT));
    box(4, preedit_bar, jui_theme_colour(theme, JUI_THEME_COLOUR_PRIMARY), jui_theme_colour(theme, JUI_THEME_COLOUR_PRIMARY));
    return 5;
}

static void emit_action(uint32_t input_sequence) {
    if (outbox_used + action_bytes > outbox_capacity) {
        return;
    }
    uint8_t *record = outbox + outbox_used;
    uint32_t words[4] = {action_bytes, kind_action, ++stats[stat_actions], input_sequence};
    memset(record, 0, action_bytes);
    memcpy(record, &words[0], 4);
    memcpy(record + 4, &words[1], 2);
    memcpy(record + 8, &words[2], 4);
    memcpy(record + 12, &words[3], 4);
    outbox_used += action_bytes;
    a11y_dirty = 1;
}

static void focus_field(uint32_t focused) {
    if (focused == field_focused) {
        return;
    }
    field_focused = focused;
    if (focused) {
        note(host_ime_area(padding, padding + button_height + gap, viewport_width - 2 * padding, field_height));
    }
}

static void on_pointer(const uint8_t *record) {
    stats[stat_pointer]++;
    stats[stat_pointer_x] = (uint32_t)(read_i32(record, 32) / pointer_unit);
    stats[stat_pointer_y] = (uint32_t)(read_i32(record, 36) / pointer_unit);
    stats[stat_buttons] = read_u32(record, 48);
    if (read_u32(record, 24) == phase_down) {
        focus_field((uint32_t)over_field());
        if (over_button()) {
            emit_action(read_u32(record, 8));
        }
    }
    note(host_cursor(over_button() ? 1 : 0));
}

static uint8_t route_name[] = "page-0";
static uint32_t routes_pushed;

static void on_route_key(uint32_t key) {
    if (key == key_route) {
        route_name[sizeof route_name - 2] = (uint8_t)('1' + routes_pushed++ % 9);
        note(host_route(0, route_name, sizeof route_name - 1));
    }
    if (key == key_route_back) {
        note(host_route(2, route_name, 0));
    }
}

static void on_key(const uint8_t *record) {
    stats[stat_key]++;
    stats[stat_last_key] = read_u32(record, 28);
    if (read_u32(record, 24) == phase_down && read_u32(record, 28) == key_dark) {
        stats[stat_dark] ^= 1;
    }
    if (read_u32(record, 24) == phase_down && read_u32(record, 28) == key_save) {
        note(host_save_begin(0, (const uint8_t *)"stub.csv", 8));
        note(host_save(0, (const uint8_t *)"a,b\n", 4));
        note(host_save(1, (const uint8_t *)"1,2\n", 4));
    }
    if (read_u32(record, 24) == phase_down) {
        on_route_key(read_u32(record, 28));
    }
}

static void on_route(const uint8_t *record) {
    uint32_t offset = read_u32(record, 24);
    uint32_t length = read_u32(record, 28);
    stats[stat_routes]++;
    stats[stat_route_tail] = length > 0 ? record[offset + length - 1] : 0;
}

static void on_text(const uint8_t *record) {
    uint32_t length = read_u32(record, 44);
    uint32_t offset = read_u32(record, 40);
    stats[stat_text]++;
    if (read_u32(record, 24) != text_commit) {
        stats[stat_preedit] = read_u32(record, 28);
        return;
    }
    stats[stat_preedit] = 0;
    if (length > 0 && typed_length + length <= text_capacity) {
        memcpy(typed + typed_length, record + offset, length);
        typed_length += length;
        stats[stat_committed] += length;
        note(host_selection(typed, typed_length));
        a11y_dirty = 1;
    }
}

static void on_viewport(const uint8_t *record) {
    stats[stat_viewport]++;
    viewport_width = read_i32(record, 24);
    viewport_height = read_i32(record, 28);
    viewport_floats[0] = (float)viewport_width;
    viewport_floats[1] = (float)viewport_height;
    viewport_floats[2] = (float)1 / (float)viewport_width;
    viewport_floats[3] = (float)1 / (float)viewport_height;
    note(host_viewport(viewport_floats));
}

static void on_preferences(const uint8_t *record) {
    stats[stat_dark] = read_u32(record, 24);
    stats[stat_contrast] = read_u32(record, 28);
    stats[stat_motion] = read_u32(record, 32);
    stats[stat_scale] = read_u32(record, 36);
}

static void on_a11y_action(const uint8_t *record) {
    if (read_u32(record, 28) == a11y_activate && read_u32(record, 24) == node_button) {
        emit_action(read_u32(record, 8));
    }
}

static void apply(const uint8_t *record, uint32_t kind) {
    stats[stat_records]++;
    if (kind == kind_hello) {
        stats[stat_hello]++;
    } else if (kind == kind_pointer) {
        on_pointer(record);
    } else if (kind == kind_key) {
        on_key(record);
    } else if (kind == kind_text) {
        on_text(record);
    } else if (kind == kind_viewport) {
        on_viewport(record);
    } else if (kind == kind_preferences) {
        on_preferences(record);
    } else if (kind == kind_route) {
        on_route(record);
    } else if (kind == kind_a11y_action) {
        on_a11y_action(record);
    } else if (kind == kind_frame) {
        stats[stat_frame]++;
    }
    dirty = 1;
}

void jui_web_start(void) {
    note(host_pipeline(stub_shader, (uint32_t)stub_shader_len));
    note(host_atlas(atlas_texels, 1, 1));
}

uint8_t *jui_web_inbox(void) {
    return inbox;
}

uint32_t jui_web_inbox_capacity(void) {
    return inbox_capacity;
}

uint32_t jui_web_accept(uint32_t length) {
    uint32_t offset = 0;
    uint32_t accepted = 0;
    while (offset + header_bytes <= length) {
        uint32_t size = read_u32(inbox, offset);
        if (size < header_bytes || size > length - offset) {
            return accepted | accept_failed;
        }
        uint16_t kind;
        memcpy(&kind, inbox + offset + 4, sizeof kind);
        apply(inbox + offset, kind);
        offset += size;
        accepted++;
    }
    return offset == length ? accepted : accepted | accept_failed;
}

typedef struct {
    uint32_t number;
    uint32_t parent;
    uint32_t role;
    uint32_t flags;
    const int32_t *area;
    const char *name;
    const char *value;
    uint32_t value_length;
} A11yNode;

static void a11y_add(const A11yNode *node) {
    uint32_t name_length = (uint32_t)strlen(node->name);
    uint32_t *words = a11y_words + a11y_used;
    const uint32_t head[a11y_node_words] = {node->number, node->parent, node->number, node->role, node->flags, (uint32_t)node->area[0],
                                            (uint32_t)node->area[1], (uint32_t)node->area[2], (uint32_t)node->area[3], name_length, node->value_length};
    memcpy(words, head, sizeof head);
    memcpy((char *)(words + a11y_node_words), node->name, name_length);
    memcpy((char *)(words + a11y_node_words) + name_length, node->value, node->value_length);
    a11y_used += a11y_node_words + (name_length + node->value_length + 3) / 4;
}

static void a11y_build(void) {
    int32_t root[4] = {0, 0, viewport_width, viewport_height};
    int32_t button[4] = {button_left_edge(), button_top_edge(), button_width, button_height};
    int32_t field[4] = {padding, padding + button_height + gap, viewport_width - 2 * padding, field_height};
    int32_t status[4] = {padding, 2 * (padding + button_height) + gap, button_width, button_height};
    a11y_words[0] = 4;
    a11y_used = 1;
    a11y_add(&(A11yNode){node_root, 0, role_group, 0, root, "Demo", "", 0});
    a11y_add(&(A11yNode){node_button, node_root, role_button, flag_focusable, button, "Send", "", 0});
    a11y_add(&(A11yNode){node_field, node_root, role_textbox, flag_focusable, field, "Message", typed, typed_length});
    a11y_add(&(A11yNode){node_status, node_root, role_status, flag_live_polite, status, status_text, "", 0});
}

static void a11y_publish(void) {
    if (!a11y_dirty) {
        return;
    }
    a11y_dirty = 0;
    memcpy(status_text, "Sent ", 5);
    status_text[5] = (char)('0' + stats[stat_actions] % 10);
    status_text[6] = 0;
    a11y_build();
    note(host_a11y(a11y_words, a11y_used * 4));
}

uint32_t jui_web_frame(void) {
    a11y_publish();
    if (!dirty) {
        return 0;
    }
    dirty = 0;
    uint32_t count = build();
    stats[stat_frames_drawn]++;
    note(host_draw(instances, count, clear_colour()));
    return frame_drew;
}

uint8_t *jui_web_outbox(void) {
    return outbox;
}

uint32_t jui_web_outbox_take(void) {
    uint32_t length = outbox_used;
    outbox_used = 0;
    return length;
}

uint32_t jui_web_stat(uint32_t index) {
    return index < stat_count ? stats[index] : 0;
}

const uint32_t *jui_web_commands(void) {
    return host_commands();
}

uint32_t jui_web_commands_take(void) {
    uint32_t count = host_command_count();
    host_commands_clear();
    return count;
}

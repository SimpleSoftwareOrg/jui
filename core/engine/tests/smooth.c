#include "smooth.h"

#include <stdio.h>

#include "core/draw/draw.h"
#include "core/host/host.h"
#include "theme/theme_axes.h"

enum {
    slot_root = 0,
    slot_card,
    slot_col,
    slot_title,
    slot_body,
    slot_row,
    slot_icon,
    slot_button,
    slot_button_text,
    atlas_side = 512,
    instance_cap = 2048
};

JuiEngine smooth_engine;
uint32_t smooth_scale = scale_three;
int32_t smooth_way = 1;
static JuiDrawing drawing;
static struct text_atlas atlas;
static struct render_instance storage[instance_cap];
static char path_buf[48];
static char text_buf[48];
static uint32_t pointer_seq = 10000;

double smooth_size(double value) {
    return value < 0.0 ? -value : value;
}

double smooth_part(double value) {
    double rem = smooth_size(value);
    while (rem >= 100.0) {
        rem -= 100.0;
    }
    while (rem >= 1.0) {
        rem -= 1.0;
    }
    return rem > 0.5 ? 1.0 - rem : rem;
}

uint64_t smooth_time(uint64_t origin, uint32_t index) {
    return origin + (uint64_t)index * us_per_sec / frame_hz;
}

void smooth_viewport(uint32_t scale) {
    static _Alignas(8) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, pointer_seq++);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, 0);
    record->width = view_css_width * scale;
    record->height = view_css_height * scale;
    record->scale = scale * jui_scale_unit;
    (void)kit_raw(&smooth_engine, buffer, records_writer_finish(&writer));
    smooth_scale = scale;
}

void smooth_pointer(const RecordsPointer *src) {
    static _Alignas(8) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, pointer_seq++);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    RecordsHeader header = record->header;
    *record = *src;
    record->header = header;
    (void)kit_raw(&smooth_engine, buffer, records_writer_finish(&writer));
}

void smooth_touch(uint32_t phase, int32_t pos_y_units, uint64_t time) {
    uint32_t buttons = (uint32_t)records_button_touch | (phase == records_pointer_up ? 0u : 1u);
    RecordsPointer src = {.phase = phase, .pos_x = (int32_t)(view_css_width * smooth_scale / 2) * jui_pointer_unit,
                          .pos_y = pos_y_units, .buttons = buttons, .time = time};
    smooth_pointer(&src);
}

static void build_card(void) {
    static const uint32_t col_kids[] = {slot_title, slot_body, slot_row};
    static const uint32_t row_kids[] = {slot_icon, slot_button};
    kit_component(&smooth_engine, slot_card, "card", "Card");
    kit_child_at(&smooth_engine, slot_card, "child", slot_col);
    kit_component(&smooth_engine, slot_col, "col", "Column");
    kit_children(&smooth_engine, slot_col, col_kids, 3);
    kit_component(&smooth_engine, slot_title, "title", "Text");
    kit_bound(&smooth_engine, slot_title, "text", "title");
    kit_component(&smooth_engine, slot_body, "body", "Text");
    kit_bound(&smooth_engine, slot_body, "text", "body");
    kit_component(&smooth_engine, slot_row, "row", "Row");
    kit_children(&smooth_engine, slot_row, row_kids, 2);
    kit_component(&smooth_engine, slot_icon, "icon", "Icon");
    kit_text(&smooth_engine, slot_icon, "name", "info");
    kit_component(&smooth_engine, slot_button, "btn", "Button");
    kit_child_at(&smooth_engine, slot_button, "child", slot_button_text);
    kit_component(&smooth_engine, slot_button_text, "btn_t", "Text");
    kit_text(&smooth_engine, slot_button_text, "text", "Open");
}

void smooth_rows(uint32_t from, uint32_t count) {
    (void)kit_data_delete(&smooth_engine, "/items");
    (void)kit_data_length(&smooth_engine, "/items", count);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path_buf, sizeof path_buf, "/items/%u/id", i);
        kit_data_number(&smooth_engine, path_buf, from + i);
        snprintf(path_buf, sizeof path_buf, "/items/%u/title", i);
        snprintf(text_buf, sizeof text_buf, "Row title number %u", from + i);
        kit_data_text(&smooth_engine, path_buf, text_buf);
        snprintf(path_buf, sizeof path_buf, "/items/%u/body", i);
        kit_data_text(&smooth_engine, path_buf, "Detail line for this card");
    }
}

void smooth_draw(void) {
    jui_engine_frame(&smooth_engine);
    (void)jui_draw_frame(&drawing, &smooth_engine, storage, instance_cap);
}

void smooth_page(uint32_t scale) {
    jui_engine_init(&smooth_engine);
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_create(&smooth_engine);
    smooth_viewport(scale);
    kit_preferences(&smooth_engine, records_motion_full, records_scroll_ios);
    kit_component(&smooth_engine, slot_root, "root", "List");
    kit_template(&smooth_engine, slot_root, slot_card, "/items");
    build_card();
    smooth_rows(first_id, row_total);
    (void)text_atlas_reset(&atlas, NULL, atlas_side);
    jui_draw_open(&drawing, &atlas);
    kit_tick(&smooth_engine, start_time);
    smooth_draw();
    smooth_way = 1;
}

static bool is_card_box(const struct render_instance *item) {
    float min_w = (float)(view_css_width * smooth_scale) * 0.8f;
    float max_w = (float)(view_css_width * smooth_scale) * 1.01f;
    float min_h = (float)(60 * smooth_scale);
    float max_h = (float)(260 * smooth_scale);
    bool box = item->params[render_param_kind] == (float)render_kind_box;
    return box && item->rect[render_width] >= min_w && item->rect[render_width] <= max_w &&
           item->rect[render_height] >= min_h && item->rect[render_height] <= max_h;
}

static bool is_bar_box(const struct render_instance *item) {
    float edge = (float)(view_css_width * smooth_scale) - (float)(20 * smooth_scale);
    float max_w = (float)(20 * smooth_scale);
    float min_h = (float)(20 * smooth_scale);
    bool box = item->params[render_param_kind] == (float)render_kind_box;
    return box && item->rect[render_left] >= edge && item->rect[render_width] <= max_w && item->rect[render_height] >= min_h;
}

double smooth_card(double previous, bool has_prev) {
    double best = -1.0;
    double best_dist = 1e9;
    double middle = (double)(view_css_height * smooth_scale / 2);
    for (uint32_t i = 0; i < drawing.list.count; i++) {
        const struct render_instance *item = &storage[i];
        if (!is_card_box(item)) {
            continue;
        }
        double top = (double)item->rect[render_top];
        double dist = has_prev ? smooth_size(top - previous) : smooth_size(top - middle);
        if (dist < best_dist) {
            best_dist = dist;
            best = top;
        }
    }
    return best;
}

bool smooth_bar(double *top_out, double *height_out) {
    for (uint32_t i = drawing.list.count; i > 0; i--) {
        if (is_bar_box(&storage[i - 1])) {
            *top_out = (double)storage[i - 1].rect[render_top];
            *height_out = (double)storage[i - 1].rect[render_height];
            return true;
        }
    }
    return false;
}

int32_t smooth_fine(void) {
    int32_t fine = 0;
    for (uint32_t i = 0; i < smooth_engine.frame.scroll_count; i++) {
        fine += smooth_engine.frame.scrolls[i].fine;
    }
    return fine / jui_pointer_unit;
}

uint64_t smooth_begin(uint64_t origin, int32_t start_dev, int32_t lead_dev) {
    smooth_touch(records_pointer_down, start_dev * jui_pointer_unit, origin);
    kit_tick(&smooth_engine, origin);
    jui_engine_frame(&smooth_engine);
    uint64_t step_time = smooth_time(origin, 1);
    smooth_touch(records_pointer_move, (start_dev - smooth_way * lead_dev) * jui_pointer_unit, step_time);
    kit_tick(&smooth_engine, step_time);
    return step_time;
}

uint64_t smooth_go_down(uint32_t wheels) {
    uint64_t now = start_time;
    for (uint32_t i = 0; i < wheels; i++) {
        kit_scroll(&smooth_engine, view_css_width / 2 * smooth_scale, view_css_height / 2 * smooth_scale, (int32_t)(100 * smooth_scale));
        now = smooth_time(start_time, i + 1);
        kit_tick(&smooth_engine, now);
        smooth_draw();
    }
    smooth_way = -1;
    return now + us_per_sec;
}

uint64_t smooth_flick(uint64_t origin, uint32_t scale) {
    int32_t start_dev = (int32_t)(drag_start_dev * scale / scale_three);
    smooth_touch(records_pointer_down, start_dev * jui_pointer_unit, origin);
    kit_tick(&smooth_engine, origin);
    jui_engine_frame(&smooth_engine);
    int32_t step = (int32_t)(flick_step_dev * scale / scale_three);
    uint64_t now = origin;
    for (uint32_t i = 1; i <= flick_moves; i++) {
        now = smooth_time(origin, i);
        smooth_touch(records_pointer_move, (start_dev - smooth_way * (int32_t)i * step) * jui_pointer_unit, now);
        kit_tick(&smooth_engine, now);
        jui_engine_frame(&smooth_engine);
    }
    smooth_touch(records_pointer_up, (start_dev - smooth_way * flick_moves * step) * jui_pointer_unit, now);
    return now;
}

uint64_t smooth_show(uint64_t time) {
    kit_tick(&smooth_engine, time);
    smooth_draw();
    return time + us_per_sec / frame_hz;
}

uint64_t smooth_fine_glide(uint32_t scale, uint32_t ticks) {
    smooth_page(scale);
    uint64_t release = smooth_flick(start_time, scale);
    uint64_t now = release;
    for (uint32_t i = 1; i < 40 && (i <= ticks || smooth_fine() == 0); i++) {
        now = release + (uint64_t)i * 15900u;
        kit_tick(&smooth_engine, now);
        smooth_draw();
    }
    return now;
}

bool smooth_press_bar(uint64_t time) {
    double top = 0.0;
    double height = 0.0;
    bool found = smooth_bar(&top, &height);
    RecordsPointer src = {.phase = records_pointer_down, .pos_x = (int32_t)(view_css_width * smooth_scale - 10) * jui_pointer_unit,
                          .pos_y = (int32_t)(top + height / 2.0) * jui_pointer_unit,
                          .buttons = (uint32_t)records_button_touch | 1u, .time = time};
    smooth_pointer(&src);
    return found;
}

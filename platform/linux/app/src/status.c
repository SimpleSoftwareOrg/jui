#include "platform/linux/app/src/status.h"

#include <stdio.h>
#include <string.h>

#include "core/sdk/sdk.h"
#include "platform/linux/transport/transport.h"
#include "render/raster/raster.h"

enum {
    status_header_words = 1,
    status_node_words = 12,
    status_word_bytes = 4,
    status_buffer_bytes = 128,
    status_scale_unit = 120,
    status_subpixel = 64,
    status_text_left = 14,
    status_text_top = 6,
    status_text_height = 14,
    status_chrome_rounds = 16,
    status_chrome_glyphs = 64,
};

static const struct render_colour status_ink = {0, 0, 0, 224};
static const struct render_colour status_fill = {255, 241, 184, 255};
static const struct render_colour status_line = {217, 179, 80, 255};
static const struct render_colour status_clear = {0, 0, 0, 0};

uint32_t app_status_phase_of(bool exit_on_disconnect, uint32_t transport_state, uint32_t failures, uint32_t seconds) {
    if (exit_on_disconnect || failures == 0) {
        return app_status_connected;
    }
    if (transport_state == transport_state_connecting) {
        return app_status_connecting;
    }
    if (transport_state == transport_state_waiting) {
        return seconds > 0 ? app_status_waiting : app_status_connecting;
    }
    return app_status_connected;
}

void app_status_format(uint32_t phase, uint32_t seconds, char *out, uint32_t capacity) {
    if (capacity == 0) {
        return;
    }
    if (phase == app_status_waiting && seconds > 0) {
        (void)snprintf(out, capacity, "Disconnected, retrying every %u s", seconds);
    } else if (phase == app_status_connecting) {
        (void)snprintf(out, capacity, "Disconnected, connecting...");
    } else {
        out[0] = 0;
    }
}

const char *app_status_access_text(uint32_t phase) {
    if (phase == app_status_waiting) {
        return "Disconnected";
    }
    if (phase == app_status_connecting) {
        return "Connecting";
    }
    return "";
}

bool app_status_step(struct app_status_view *view, const struct app_status_input *input, bool *access_changed) {
    uint32_t phase = app_status_phase_of(input->exit_on_disconnect, input->transport_state, input->failures, input->seconds);
    uint32_t shown_seconds = phase == app_status_waiting ? input->interval_seconds : 0u;
    bool phase_changed = phase != view->phase;
    bool text_changed = phase_changed || (phase == app_status_waiting && shown_seconds != view->seconds);
    *access_changed = phase_changed;
    if (!text_changed) {
        return false;
    }
    view->phase = phase;
    view->seconds = shown_seconds;
    app_status_format(phase, shown_seconds, view->text, sizeof view->text);
    return true;
}

bool app_status_needs_access(const AccessTree *tree, uint32_t phase) {
    return phase != app_status_connected && access_node(tree, app_status_node_id) == NULL;
}

static uint32_t clamp_nonneg(int32_t value) {
    return value > 0 ? (uint32_t)value : 0u;
}

uint32_t app_status_pack(uint8_t *buffer, uint32_t phase, struct app_status_place place) {
    bool removed = phase == app_status_connected;
    const char *text = app_status_access_text(phase);
    uint32_t length = removed ? 0u : (uint32_t)strlen(text);
    uint32_t flags = removed ? sdk_a11y_removed : sdk_a11y_live_polite;
    uint32_t words[status_header_words + status_node_words] = {
        1u, app_status_node_id, access_none, 0u, sdk_role_status, flags, 0u, clamp_nonneg(place.top), clamp_nonneg(place.width),
        clamp_nonneg(place.height), length, 0u, 0u,
    };
    uint32_t padded = (length + status_word_bytes - 1u) / status_word_bytes * status_word_bytes;
    uint32_t total = (uint32_t)sizeof words + padded;
    memset(buffer, 0, total);
    memcpy(buffer, words, sizeof words);
    if (length > 0) {
        memcpy(buffer + sizeof words, text, length);
    }
    return total;
}

bool app_status_apply_access(AccessTree *tree, uint32_t phase, struct app_status_place place) {
    uint8_t buffer[status_buffer_bytes];
    uint32_t size = app_status_pack(buffer, phase, place);
    return access_apply(tree, buffer, size);
}

static bool place_matches(const AccessNode *node, struct app_status_place place) {
    return node->top == (int32_t)clamp_nonneg(place.top) && node->width == (int32_t)clamp_nonneg(place.width) &&
           node->height == (int32_t)clamp_nonneg(place.height);
}

bool app_status_follow_access(AccessTree *tree, uint32_t phase, struct app_status_place place) {
    if (phase == app_status_connected) {
        return false;
    }
    const AccessNode *node = access_node(tree, app_status_node_id);
    if (node != NULL && place_matches(node, place)) {
        return false;
    }
    return app_status_apply_access(tree, phase, place);
}

int32_t app_status_wait(int32_t wait, bool disconnected) {
    if (!disconnected) {
        return wait;
    }
    if (wait < app_status_wait_min_ms) {
        return app_status_wait_min_ms;
    }
    return wait > app_status_wait_max_ms ? app_status_wait_max_ms : wait;
}

static int32_t bar_device(int32_t scale, int32_t logical) {
    return (int32_t)((int64_t)logical * scale * status_subpixel / status_scale_unit);
}

static void bar_box(struct app_status_bar *bar, int32_t top, int32_t height, struct render_colour fill) {
    struct render_box_style style = {{0, 0, 0, 0}, 0, fill, status_clear};
    struct render_area area = {0, bar_device(bar->scale, top), bar_device(bar->scale, bar->width), bar_device(bar->scale, height)};
    (void)render_list_box(bar->list, &area, &style);
}

uint32_t app_status_draw_bar(struct app_status_bar *bar) {
    struct render_surface surface = {clamp_nonneg(bar->buffer_width), clamp_nonneg(bar->buffer_height), app_chrome_side, app_chrome_side};
    render_list_reset(bar->list, bar->storage, bar->capacity, &surface);
    bar_box(bar, 0, bar->height, status_fill);
    bar_box(bar, bar->height - 1, 1, status_line);
    struct text_style style = {bar->font, bar_device(bar->scale, status_text_height), status_ink};
    struct text_span span = {(const uint8_t *)bar->text, (uint32_t)strlen(bar->text)};
    struct text_canvas canvas = {.list = bar->list, .atlas = bar->atlas};
    struct text_pen pen = {bar_device(bar->scale, status_text_left), bar_device(bar->scale, status_text_top) + text_ascent(&style)};
    return text_draw(&canvas, &style, span, pen);
}

static uint32_t paint_with_steps(struct text_atlas *atlas, void *context, app_status_paint_fn paint) {
    uint32_t missing = paint(context);
    for (uint32_t round = 0; round < status_chrome_rounds && missing > 0; round++) {
        (void)text_atlas_step(atlas, status_chrome_glyphs);
        missing = paint(context);
    }
    return missing;
}

static uint32_t try_words(const struct app_status_title *title, const struct text_font *font, const char *words) {
    struct text_style style = {font, status_text_height * status_subpixel, status_ink};
    struct text_canvas canvas = {.list = title->list, .atlas = title->atlas};
    struct text_span span = {(const uint8_t *)words, (uint32_t)strlen(words)};
    struct text_pen pen = {0, text_ascent(&style)};
    return text_draw(&canvas, &style, span, pen);
}

static uint32_t try_title(void *context) {
    const struct app_status_title *title = (const struct app_status_title *)context;
    struct render_surface surface = {app_chrome_side, app_chrome_side, app_chrome_side, app_chrome_side};
    render_list_reset(title->list, title->storage, title->capacity, &surface);
    return try_words(title, title->strong, title->text) + try_words(title, title->regular, "\xE2\x80\x93\xC3\x97");
}

uint32_t app_status_title_missing(struct app_status_title *title) {
    return paint_with_steps(title->atlas, title, try_title);
}

static void draw_title_part(struct app_status_chrome *chrome) {
    if (*chrome->bar_used_atlas) {
        (void)chrome->reset_atlas(chrome->context);
        *chrome->bar_used_atlas = false;
    }
    chrome->title_missing = paint_with_steps(chrome->atlas, chrome->context, chrome->paint_title);
    int32_t title_rows = chrome->title_rows;
    if (title_rows > chrome->buffer_height) {
        title_rows = chrome->buffer_height;
    }
    struct render_atlas view = text_atlas_view(chrome->atlas);
    struct raster_rows rows = {chrome->pixels, clamp_nonneg(chrome->buffer_width), 0, clamp_nonneg(title_rows)};
    raster_rows(chrome->list, &view, &rows);
}

static void draw_bar_part(struct app_status_chrome *chrome) {
    int32_t title_rows = chrome->title_rows;
    if (!chrome->disconnected || title_rows >= chrome->buffer_height) {
        chrome->bar_missing = 0;
        return;
    }
    *chrome->bar_used_atlas = true;
    (void)chrome->reset_atlas(chrome->context);
    chrome->bar_missing = paint_with_steps(chrome->atlas, chrome->context, chrome->paint_bar);
    int32_t status_rows = chrome->status_rows;
    if (title_rows + status_rows > chrome->buffer_height) {
        status_rows = chrome->buffer_height - title_rows;
    }
    struct render_atlas view = text_atlas_view(chrome->atlas);
    size_t offset = (size_t)title_rows * (size_t)chrome->buffer_width * raster_pixel_bytes;
    struct raster_rows rows = {chrome->pixels + offset, clamp_nonneg(chrome->buffer_width), 0, clamp_nonneg(status_rows)};
    raster_rows(chrome->list, &view, &rows);
}

void app_status_draw_chrome(struct app_status_chrome *chrome) {
    draw_title_part(chrome);
    draw_bar_part(chrome);
}

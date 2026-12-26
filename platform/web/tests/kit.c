#include "kit.h"

#include <string.h>

#include "core/core.h"

enum {
    step_us = 16000,
    pixel = 64
};

static RecordsWriter writer;
static uint64_t clock_us;

uint64_t kit_time(void) {
    return clock_us;
}

void kit_set_time(uint64_t time) {
    clock_us = time;
}

void *kit_start(uint32_t kind) {
    return records_writer_start(&writer, kind, 0);
}

RecordsSpan kit_tail(const uint8_t *bytes, uint32_t length) {
    return records_writer_tail(&writer, bytes, length);
}

RecordsSpan kit_text(const char *value) {
    return records_writer_tail(&writer, value, (uint32_t)strlen(value));
}

void kit_open(void) {
    records_writer_open(&writer, jui_core_inbox(), jui_web_inbox_capacity(), 1);
}

void kit_close(void) {
    (void)records_writer_finish(&writer);
}

uint32_t kit_send(void) {
    return jui_web_accept(writer.used);
}

void kit_component(uint32_t slot, const char *identifier, const char *type) {
    RecordsComponent *component = kit_start(records_kind_component);
    component->component = slot;
    component->type = RECORDS_NONE;
    component->component_id = kit_text(identifier);
    component->type_name = kit_text(type);
    kit_close();
}

void kit_property(uint32_t slot, const char *key, const char *value) {
    RecordsProperty *property = kit_start(records_kind_property);
    property->component = slot;
    property->key = RECORDS_NONE;
    property->value = records_value_string;
    property->key_name = kit_text(key);
    property->text = kit_text(value);
    kit_close();
}

void kit_children(uint32_t slot, const uint32_t *list, uint32_t count) {
    RecordsChildren *children = kit_start(records_kind_children);
    children->component = slot;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = count;
    children->key_name = kit_text("children");
    children->list = records_writer_tail(&writer, list, count * (uint32_t)sizeof list[0]);
    kit_close();
}

void kit_viewport(uint32_t width, uint32_t height, uint32_t scale) {
    RecordsViewport *viewport = kit_start(records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = scale;
    kit_close();
}

void kit_surface(void) {
    RecordsCatalog *catalog = kit_start(records_kind_catalog);
    catalog->catalog_id = kit_text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    kit_close();
    RecordsSurfaceCreate *surface = kit_start(records_kind_surface_create);
    surface->surface_id = kit_text("main");
    kit_close();
}

void kit_pointer(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons) {
    RecordsPointer *pointer = kit_start(records_kind_pointer);
    clock_us += step_us;
    pointer->time = clock_us;
    pointer->phase = phase;
    pointer->pos_x = (int32_t)(left * pixel);
    pointer->pos_y = (int32_t)(top * pixel);
    pointer->buttons = buttons;
    kit_close();
}

void kit_tick_at(uint64_t time) {
    clock_us = time;
    kit_open();
    RecordsFrame *frame = kit_start(records_kind_frame);
    frame->time = time;
    kit_close();
    (void)kit_send();
}

void kit_tick(void) {
    kit_tick_at(clock_us + step_us);
}

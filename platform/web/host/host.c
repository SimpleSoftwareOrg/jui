#include "platform/web/host/host.h"

#include <string.h>

static uint32_t commands[host_command_capacity][host_command_words];
static uint32_t command_count;

static bool push(uint32_t operation, uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) {
    if (command_count >= host_command_capacity) {
        return false;
    }
    uint32_t *row = commands[command_count++];
    row[0] = operation;
    row[1] = first;
    row[2] = second;
    row[3] = third;
    row[4] = fourth;
    return true;
}

static uint32_t address(const void *pointer) {
    return (uint32_t)(uintptr_t)pointer;
}

bool host_pipeline(const uint8_t *source, uint32_t length) {
    return push(host_op_pipeline, address(source), length, 0, 0);
}

bool host_atlas(const uint8_t *texels, uint32_t width, uint32_t height) {
    return push(host_op_atlas, address(texels), width, height, 0);
}

bool host_atlas_tile(const uint8_t *texels, uint32_t position, uint32_t size) {
    return push(host_op_atlas_tile, address(texels), position, size, 0);
}

bool host_sign(const uint8_t *signs, uint32_t length) {
    return push(host_op_sign, address(signs), length, 0, 0);
}

bool host_picture(const char *url, uint32_t placed, uint32_t number, uint32_t size) {
    return push(host_op_picture, address(url), placed, number, size);
}

bool host_viewport(const float *size_and_inverse) {
    return push(host_op_viewport, address(size_and_inverse), 0, 0, 0);
}

bool host_draw(const void *instances, uint32_t count, uint32_t clear) {
    return host_draw_part(instances, count, clear, 0);
}

bool host_draw_part(const void *instances, uint32_t count, uint32_t clear, uint32_t place) {
    return push(host_op_draw, address(instances), count, clear, place);
}

bool host_ime_area(int32_t left, int32_t top, int32_t width, int32_t height) {
    return push(host_op_ime_area, (uint32_t)left, (uint32_t)top, (uint32_t)width, (uint32_t)height);
}

bool host_selection(const char *text, uint32_t length) {
    return push(host_op_selection, address(text), length, 0, 0);
}

bool host_cursor(uint32_t code) {
    return push(host_op_cursor, code, 0, 0, 0);
}

bool host_log(const char *text, uint32_t length) {
    return push(host_op_log, address(text), length, 0, 0);
}

bool host_a11y(const void *update, uint32_t length) {
    return push(host_op_a11y, address(update), length, 0, 0);
}

bool host_catalog(const char *identifier, uint32_t length) {
    return push(host_op_catalog, address(identifier), length, 0, 0);
}

bool host_clipboard(uint32_t requests, const uint8_t *clip, uint32_t length) {
    return push(host_op_clipboard, requests, address(clip), length, 0);
}

bool host_save_begin(uint32_t mime, const uint8_t *name, uint32_t length) {
    return push(host_op_save_begin, mime, address(name), length, 0);
}

bool host_save(uint32_t end, const uint8_t *bytes, uint32_t length) {
    return push(host_op_save, end, address(bytes), length, 0);
}

bool host_route(uint32_t how, const uint8_t *route, uint32_t length) {
    return push(host_op_route, how, address(route), length, 0);
}

const uint32_t *host_commands(void) {
    return &commands[0][0];
}

uint32_t host_command_count(void) {
    return command_count;
}

void host_commands_clear(void) {
    command_count = 0;
}

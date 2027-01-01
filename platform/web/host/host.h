#ifndef JUI_PLATFORM_WEB_HOST_HOST_H
#define JUI_PLATFORM_WEB_HOST_HOST_H

#include <stdbool.h>
#include <stdint.h>

enum {
    host_command_words = 5,
    host_command_capacity = 256,
    host_half_bits = 16
};

enum {
    host_op_pipeline = 1,
    host_op_atlas,
    host_op_viewport,
    host_op_draw,
    host_op_ime_area,
    host_op_selection,
    host_op_cursor,
    host_op_log,
    host_op_a11y,
    host_op_catalog,
    host_op_atlas_tile,
    host_op_picture,
    host_op_clipboard,
    host_op_save_begin,
    host_op_save,
    host_op_route,
    host_op_sign
};

__attribute__((warn_unused_result)) bool host_push(uint32_t operation, uint32_t first, uint32_t second, uint32_t third, uint32_t fourth);
__attribute__((warn_unused_result)) uint32_t host_address(const void *pointer);

__attribute__((warn_unused_result)) static inline bool host_pipeline(const uint8_t *source, uint32_t length) {
    return host_push(host_op_pipeline, host_address(source), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_atlas(const uint8_t *texels, uint32_t width, uint32_t height) {
    return host_push(host_op_atlas, host_address(texels), width, height, 0);
}

__attribute__((warn_unused_result)) static inline bool host_sign(const uint8_t *signs, uint32_t length) {
    return host_push(host_op_sign, host_address(signs), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_atlas_tile(const uint8_t *texels, uint32_t position, uint32_t size) {
    return host_push(host_op_atlas_tile, host_address(texels), position, size, 0);
}

__attribute__((warn_unused_result)) static inline bool host_picture(const char *url, uint32_t placed, uint32_t number, uint32_t size) {
    return host_push(host_op_picture, host_address(url), placed, number, size);
}

__attribute__((warn_unused_result)) static inline bool host_viewport(const float *size_and_inverse) {
    return host_push(host_op_viewport, host_address(size_and_inverse), 0, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_draw_part(const void *instances, uint32_t count, uint32_t clear,
                                                                      uint32_t place) {
    return host_push(host_op_draw, host_address(instances), count, clear, place);
}

__attribute__((warn_unused_result)) static inline bool host_draw(const void *instances, uint32_t count, uint32_t clear) {
    return host_draw_part(instances, count, clear, 0);
}

__attribute__((warn_unused_result)) static inline bool host_ime_area(int32_t left, int32_t top, int32_t width, int32_t height) {
    return host_push(host_op_ime_area, (uint32_t)left, (uint32_t)top, (uint32_t)width, (uint32_t)height);
}

__attribute__((warn_unused_result)) static inline bool host_selection(const char *text, uint32_t length) {
    return host_push(host_op_selection, host_address(text), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_cursor(uint32_t code) {
    return host_push(host_op_cursor, code, 0, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_log(const char *text, uint32_t length) {
    return host_push(host_op_log, host_address(text), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_a11y(const void *update, uint32_t length) {
    return host_push(host_op_a11y, host_address(update), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_catalog(const char *identifier, uint32_t length) {
    return host_push(host_op_catalog, host_address(identifier), length, 0, 0);
}

__attribute__((warn_unused_result)) static inline bool host_clipboard(uint32_t requests, const uint8_t *clip, uint32_t length) {
    return host_push(host_op_clipboard, requests, host_address(clip), length, 0);
}

__attribute__((warn_unused_result)) static inline bool host_save_begin(uint32_t mime, const uint8_t *name, uint32_t length) {
    return host_push(host_op_save_begin, mime, host_address(name), length, 0);
}

__attribute__((warn_unused_result)) static inline bool host_save(uint32_t end, const uint8_t *bytes, uint32_t length) {
    return host_push(host_op_save, end, host_address(bytes), length, 0);
}

__attribute__((warn_unused_result)) static inline bool host_route(uint32_t how, const uint8_t *route, uint32_t length) {
    return host_push(host_op_route, how, host_address(route), length, 0);
}

__attribute__((warn_unused_result)) const uint32_t *host_commands(void);
__attribute__((warn_unused_result)) uint32_t host_command_count(void);
void host_commands_clear(void);

#endif

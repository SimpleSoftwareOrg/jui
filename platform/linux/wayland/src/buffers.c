#define _GNU_SOURCE 1

#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "platform/linux/wayland/src/internal.h"
#include "rt/conv.h"

enum { pixel_bytes = 4, format_xrgb8888 = 1 };

static void drop_buffers(struct wayland_window *window) {
    for (uint32_t index = 0; index < buffer_count; index++) {
        struct window_buffer *buffer = &window->buffers[index];
        if (buffer->handle != 0) {
            wire_begin(&window->wire, buffer->handle, wl_buffer_destroy);
            wire_end(&window->wire);
            window->kinds[buffer->handle] = kind_dead;
        }
        *buffer = (struct window_buffer){0, NULL, 0, 0, false};
    }
    if (window->ids.pool != 0) {
        wire_begin(&window->wire, window->ids.pool, wl_shm_pool_destroy);
        wire_end(&window->wire);
        window->kinds[window->ids.pool] = kind_dead;
        window->ids.pool = 0;
    }
    if (window->pool_memory != NULL) {
        munmap(window->pool_memory, window->pool_bytes);
        window->pool_memory = NULL;
    }
    if (window->pool_file >= 0) {
        close(window->pool_file);
        window->pool_file = -1;
    }
}

static int memory_file(void) {
    int32_t file = -1;
    return conv_i64_to_i32(syscall(SYS_memfd_create, "jui-frame", MFD_CLOEXEC), &file) == CONV_OK ? file : -1;
}

static bool open_pool(struct wayland_window *window, size_t bytes) {
    window->pool_file = memory_file();
    if (window->pool_file < 0 || ftruncate(window->pool_file, (off_t)bytes) != 0) {
        return false;
    }
    void *memory = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, window->pool_file, 0);
    if (memory == MAP_FAILED) {
        return false;
    }
    window->pool_memory = memory;
    window->pool_bytes = bytes;
    window->ids.pool = window_new_id(window, kind_pool);
    wire_begin(&window->wire, window->ids.shm, wl_shm_create_pool);
    wire_uint(&window->wire, window->ids.pool);
    wire_fd(&window->wire, window->pool_file);
    wire_int(&window->wire, (int32_t)bytes);
    wire_end(&window->wire);
    return true;
}

static void make_buffer(struct wayland_window *window, uint32_t index, struct wayland_size size) {
    size_t frame_bytes = (size_t)size.buffer_width * (size_t)size.buffer_height * pixel_bytes;
    struct window_buffer *buffer = &window->buffers[index];
    buffer->handle = window_new_id(window, kind_buffer);
    buffer->pixels = window->pool_memory + frame_bytes * index;
    buffer->width = size.buffer_width;
    buffer->height = size.buffer_height;
    wire_begin(&window->wire, window->ids.pool, wl_shm_pool_create_buffer);
    wire_uint(&window->wire, buffer->handle);
    wire_int(&window->wire, (int32_t)(frame_bytes * index));
    wire_int(&window->wire, size.buffer_width);
    wire_int(&window->wire, size.buffer_height);
    wire_int(&window->wire, size.buffer_width * pixel_bytes);
    wire_uint(&window->wire, format_xrgb8888);
    wire_end(&window->wire);
}

bool buffers_prepare(struct wayland_window *window) {
    struct wayland_size size = wayland_size(window);
    const struct window_buffer *first = &window->buffers[0];
    if (first->pixels != NULL && first->width == size.buffer_width && first->height == size.buffer_height) {
        return true;
    }
    drop_buffers(window);
    size_t frame_bytes = (size_t)size.buffer_width * (size_t)size.buffer_height * pixel_bytes;
    if (frame_bytes == 0 || !open_pool(window, frame_bytes * buffer_count)) {
        drop_buffers(window);
        return false;
    }
    for (uint32_t index = 0; index < buffer_count; index++) {
        make_buffer(window, index, size);
    }
    return true;
}

void buffers_release(struct wayland_window *window, uint32_t handle) {
    for (uint32_t index = 0; index < buffer_count; index++) {
        if (window->buffers[index].handle == handle) {
            window->buffers[index].busy = false;
        }
    }
}

uint8_t *wayland_pixels(struct wayland_window *window) {
    if (!buffers_prepare(window)) {
        return NULL;
    }
    for (uint32_t index = 0; index < buffer_count; index++) {
        if (!window->buffers[index].busy) {
            window->drawn = index;
            return window->buffers[index].pixels;
        }
    }
    return NULL;
}

void wayland_close(struct wayland_window *window) {
    drop_buffers(window);
    keyboard_release(&window->keys);
    wire_flush(&window->wire);
    wire_close(&window->wire);
}

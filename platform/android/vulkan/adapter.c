#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/system_properties.h>
#include <unistd.h>

#include "vulkan_renderer.h"

enum adapter_constants { adapter_property_bytes = 92, adapter_line_bytes = 1024, standard_error = 2 };

static const char *const adapter_tag = "jui";
static int forward_pipe[2] = {-1, -1};

bool juivk_start(uint32_t width, uint32_t height, uint32_t capacity, const struct render_atlas *atlas);
bool juivk_atlas(const struct render_atlas *atlas, const struct render_area *dirty);
bool juivk_tile(const uint8_t *texels, int32_t stride, const struct render_area *area);
bool juivk_draw(const struct render_list *list);
bool juivk_part(const struct render_list *list);
const uint8_t *juivk_pixels(void);
uint32_t juivk_messages(void);
void juivk_stop(void);

static bool property_on(const char *name) {
    char value[adapter_property_bytes];
    return __system_property_get(name, value) > 0 && strcmp(value, "1") == 0;
}

static void *forward_lines(void *unused) {
    (void)unused;
    char line[adapter_line_bytes];
    ssize_t length = 0;
    while ((length = read(forward_pipe[0], line, sizeof line - 1u)) > 0) {
        line[length] = 0;
        (void)__android_log_write(ANDROID_LOG_WARN, adapter_tag, line);
    }
    return NULL;
}

static void forward_errors(void) {
    pthread_t thread;
    if (forward_pipe[0] >= 0 || pipe(forward_pipe) != 0) {
        return;
    }
    if (dup2(forward_pipe[1], standard_error) < 0 || pthread_create(&thread, NULL, forward_lines, NULL) != 0) {
        return;
    }
    (void)setvbuf(stderr, NULL, _IOLBF, 0);
    (void)pthread_detach(thread);
}

static bool start_with(const struct vulkan_renderer_config *config, const struct render_atlas *atlas) {
    struct render_area whole = {0, 0, (int32_t)atlas->width, (int32_t)atlas->height};
    if (vulkan_renderer_start(config) && (atlas->texels == NULL || vulkan_renderer_atlas(atlas, &whole))) {
        struct vulkan_renderer_report report = vulkan_renderer_report();
        (void)__android_log_print(ANDROID_LOG_INFO, adapter_tag, "vulkan device %s, validation %d", report.device_name, config->validate ? 1 : 0);
        return true;
    }
    vulkan_renderer_stop();
    return false;
}

bool juivk_start(uint32_t width, uint32_t height, uint32_t capacity, const struct render_atlas *atlas) {
    struct vulkan_renderer_config config = {width, height, capacity, atlas->width, property_on("debug.jui.validate"), false};
    forward_errors();
    if (start_with(&config, atlas)) {
        return true;
    }
    (void)__android_log_print(ANDROID_LOG_WARN, adapter_tag, "vulkan start failed, validation %d", config.validate ? 1 : 0);
    if (!config.validate) {
        return false;
    }
    config.validate = false;
    return start_with(&config, atlas);
}

bool juivk_atlas(const struct render_atlas *atlas, const struct render_area *dirty) {
    return atlas->texels != NULL && vulkan_renderer_atlas(atlas, dirty);
}

bool juivk_tile(const uint8_t *texels, int32_t stride, const struct render_area *area) {
    return vulkan_renderer_tile(texels, stride, area);
}

bool juivk_draw(const struct render_list *list) {
    return vulkan_renderer_draw(list);
}

bool juivk_part(const struct render_list *list) {
    return vulkan_renderer_part(list);
}

const uint8_t *juivk_pixels(void) {
    return vulkan_renderer_pixels();
}

uint32_t juivk_messages(void) {
    return vulkan_renderer_report().validation_messages;
}

void juivk_stop(void) {
    vulkan_renderer_stop();
}

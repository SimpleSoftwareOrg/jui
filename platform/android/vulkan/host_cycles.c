#include <stdio.h>

#include "platform/android/lifecycle/lifecycle.h"
#include "render/scenes/scenes.h"
#include "vulkan_renderer.h"

enum host_constants { cycle_count = 1000, phone_width = 540, phone_height = 960, host_capacity = 256 };

struct host_run {
    struct lifecycle_state state;
    struct render_instance storage[host_capacity];
    bool running;
    uint32_t width;
    uint32_t height;
    uint32_t restarts;
    uint32_t frames;
    uint32_t failures;
    uint32_t messages;
};

static struct host_run run;

static void stop_renderer(void) {
    if (run.running) {
        run.messages += vulkan_renderer_report().validation_messages;
        vulkan_renderer_stop();
        run.running = false;
    }
}

static bool start_renderer(uint32_t width, uint32_t height) {
    const struct render_atlas *atlas = scenes_atlas();
    struct vulkan_renderer_config config = {width, height, host_capacity, atlas->width, true};
    struct render_area whole = {0, 0, (int32_t)atlas->width, (int32_t)atlas->height};
    run.running = vulkan_renderer_start(&config) && vulkan_renderer_atlas(atlas, &whole);
    run.width = width;
    run.height = height;
    run.restarts++;
    return run.running;
}

static void attach(void) {
    if (run.running && run.width == run.state.width && run.height == run.state.height) {
        return;
    }
    stop_renderer();
    run.failures += start_renderer(run.state.width, run.state.height) ? 0u : 1u;
}

static void draw(void) {
    const struct render_atlas *atlas = scenes_atlas();
    struct render_surface surface = {run.state.width, run.state.height, atlas->width, atlas->height};
    struct render_list list;
    render_list_reset(&list, run.storage, host_capacity, &surface);
    bool built = scenes_build(scenes_text_field, &list) && scenes_build(scenes_shadows, &list);
    run.failures += built && run.running && vulkan_renderer_draw(&list) ? 0u : 1u;
    run.frames++;
}

static void send(uint32_t kind, uint32_t width, uint32_t height) {
    struct lifecycle_event event = {kind, width, height};
    uint32_t orders = lifecycle_apply(&run.state, &event);
    if ((orders & lifecycle_order_attach) != 0) {
        attach();
    }
    if ((orders & lifecycle_order_draw) != 0) {
        draw();
    }
}

static void round_trip(void) {
    send(lifecycle_paused, 0, 0);
    send(lifecycle_focus_lost, 0, 0);
    send(lifecycle_window_lost, 0, 0);
    send(lifecycle_stopped, 0, 0);
    send(lifecycle_started, 0, 0);
    send(lifecycle_resumed, 0, 0);
    send(lifecycle_window_made, run.state.width, run.state.height);
    send(lifecycle_focus_gained, 0, 0);
    send(lifecycle_window_resized, run.state.height, run.state.width);
}

int main(void) {
    lifecycle_reset(&run.state);
    send(lifecycle_started, 0, 0);
    send(lifecycle_resumed, 0, 0);
    send(lifecycle_window_made, phone_width, phone_height);
    for (uint32_t cycle = 0; cycle < cycle_count; cycle++) {
        round_trip();
    }
    send(lifecycle_finished, 0, 0);
    stop_renderer();
    bool balanced = lifecycle_balanced(&run.state) && run.state.refused == 0;
    printf("host cycles: %u cycles, %u renderer starts, %u frames, %u failures, %u validation messages, lifecycle %s\n", cycle_count,
           run.restarts, run.frames, run.failures, run.messages, balanced ? "balanced" : "unbalanced");
    return run.failures == 0 && run.messages == 0 && balanced ? 0 : 1;
}

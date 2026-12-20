#define _GNU_SOURCE 1

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "platform/linux/atspi/atspi.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum { micros = 1000000, nanos_per_micro = 1000, millis = 1000, pixel_bytes = 4, red = 0, blue = 2, script_wait_ms = 20, poll_extra = 2 };

static struct app_state app;
static volatile sig_atomic_t upload_wanted;

static void want_upload(int signal_number) {
    upload_wanted = signal_number;
}

static uint64_t clock_micros(clockid_t clock) {
    struct timespec now;
    clock_gettime(clock, &now);
    return (uint64_t)now.tv_sec * micros + (uint64_t)now.tv_nsec / nanos_per_micro;
}

static void swap_channels(uint8_t *pixels, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint8_t *texel = pixels + index * pixel_bytes;
        uint8_t kept = texel[red];
        texel[red] = texel[blue];
        texel[blue] = kept;
    }
}

void app_save(const char *path, const uint8_t *pixels, struct wayland_size size) {
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fprintf(file, "P6 %d %d 255\n", size.buffer_width, size.buffer_height);
    for (size_t index = 0; index < (size_t)size.buffer_width * (size_t)size.buffer_height; index++) {
        const uint8_t *texel = pixels + index * pixel_bytes;
        uint8_t colour[3] = {texel[red], texel[1], texel[blue]};
        fwrite(colour, 1, sizeof colour, file);
    }
    fclose(file);
}

static void follow_access(void) {
    uint32_t length = 0;
    const uint8_t *update = client_access(&length);
    if (length > 0) {
        (void)access_apply(&app.access, update, length);
    }
    app.again = app.again || client_access_pending();
    const AccessNode *focused = access_focused(&app.access);
    if (focused != NULL && focused->role == sdk_role_textbox && app.size.scale > 0) {
        int32_t across = focused->left * app_scale_unit / (int32_t)app.size.scale;
        int32_t down = focused->top * app_scale_unit / (int32_t)app.size.scale + app_title_height;
        wayland_text_area(app.window, across, down, focused->height * app_scale_unit / (int32_t)app.size.scale);
    }
}

static void draw_frame(void) {
    uint8_t *pixels = wayland_pixels(app.window);
    if (pixels == NULL) {
        return;
    }
    app.size = wayland_size(app.window);
    uint64_t begun = clock_micros(CLOCK_MONOTONIC);
    app_present(&app, pixels);
    app_timing_note(clock_micros(CLOCK_MONOTONIC) - begun);
    follow_access();
    app_script_capture(&app, pixels);
    bool last = app.options.frame_limit > 0 && app.frames + 1 >= app.options.frame_limit;
    if (last && app.options.shot != NULL) {
        app_save(app.options.shot, pixels, app.size);
    }
    swap_channels(pixels, (size_t)app.size.buffer_width * (size_t)app.size.buffer_height);
    wayland_present(app.window);
    app.dirty = false;
    app.frames++;
}

static int32_t wait_ms(bool scripted) {
    int32_t wait = wayland_wait_ms(app.window);
    uint64_t wake = client_wake_at();
    if (wake != UINT64_MAX) {
        uint64_t left = wake > app.now ? (wake - app.now) / millis + 1 : 0;
        wait = wait < 0 || (uint64_t)wait > left ? (int32_t)(left < INT32_MAX ? left : INT32_MAX) : wait;
    }
    bool wanted = (app.dirty || app.again) && wayland_ready(app.window);
    wait = wanted ? 0 : wait;
    return scripted && (wait < 0 || wait > script_wait_ms) ? script_wait_ms : wait;
}

static void take_input(void) {
    struct wayland_input input;
    bool scripted = app.options.script != NULL && !app_script_done();
    while (wayland_next_input(app.window, &input)) {
        bool seat = input.kind != wayland_input_paste && input.kind != wayland_input_focus;
        if (!scripted || !seat) {
            app_input(&app, &input);
        }
    }
    struct wayland_size size = wayland_size(app.window);
    if (size.buffer_width != app.size.buffer_width || size.buffer_height != app.size.buffer_height || size.scale != app.size.scale) {
        app.size = size;
        app_viewport(&app);
        app.dirty = true;
    }
}

static void serve_accessibility(void) {
    AtspiPlace place = {0, app_title_pixels(&app), app.size.scale, "JUI"};
    AtspiRequest request = atspi_step(&app.access, place);
    const AccessNode *node = request.action == records_a11y_activate ? access_node(&app.access, request.identity) : NULL;
    if (node != NULL) {
        app_tap(&app, node);
        app.dirty = true;
    }
}

static void step(bool scripted) {
    struct pollfd watched[poll_extra + client_poll_count] = {{wayland_fd(app.window), POLLIN, 0}, {atspi_descriptor(), POLLIN, 0}};
    uint32_t count = poll_extra + client_descriptors(watched + poll_extra, client_poll_count);
    (void)poll(watched, count, wait_ms(scripted));
    app.running = wayland_dispatch(app.window, 0) && app.running;
    app.now = clock_micros(CLOCK_MONOTONIC);
    app.wall = clock_micros(CLOCK_REALTIME) / millis;
    app.dirty = client_step(app.now) || app.dirty;
    take_input();
    serve_accessibility();
    if ((app.dirty || app.again) && wayland_ready(app.window)) {
        draw_frame();
    }
    app_clipboard(&app);
    app.dirty = app_fallback_step(&app) || app.dirty;
    app.dirty = app_script_step(&app) || app.dirty;
    if (upload_wanted != 0) {
        upload_wanted = 0;
        (void)app_upload_replay(app.options.upload);
    }
}

static void run(void) {
    while (app.running && !wayland_closed(app.window)) {
        bool scripted = !app_script_done();
        step(scripted);
        bool counted = app.options.frame_limit > 0 && app.frames >= app.options.frame_limit;
        app.running = app.running && !counted && !(app.options.script != NULL && app_script_done());
        app.dirty = app.dirty || (app.options.frame_limit > 0 && !scripted);
    }
}

static const char usage[] = "usage: jui-linux [--agent URL] [--actions URL] [--fonts DIR] [--theme ant|material] [--dark] [--frames N] [--shot FILE.ppm] "
                            "[--script FILE] [--replay-upload URL|none] [--timing FILE.json]\n";

static bool replay_option(const char *name, const char *value) {
    struct app_options *options = &app.options;
    if (strcmp(name, "--replay-upload") == 0) {
        options->upload = value;
    } else if (strcmp(name, "--timing") == 0) {
        options->timing = value;
    } else {
        return false;
    }
    return true;
}

static bool option(int argc, char **argv, int *index) {
    const char *name = argv[*index];
    const char *value = *index + 1 < argc ? argv[*index + 1] : NULL;
    struct app_options *options = &app.options;
    if (strcmp(name, "--dark") == 0) {
        options->mode = JUI_THEME_MODE_DARK;
        return true;
    }
    *index += 1;
    if (value == NULL) {
        return false;
    }
    if (strcmp(name, "--agent") == 0) {
        options->stream_url = value;
    } else if (strcmp(name, "--actions") == 0) {
        options->action_url = value;
    } else if (strcmp(name, "--fonts") == 0) {
        options->fonts = value;
    } else if (strcmp(name, "--script") == 0) {
        options->script = value;
    } else if (strcmp(name, "--shot") == 0) {
        options->shot = value;
    } else if (strcmp(name, "--frames") == 0) {
        options->frame_limit = (uint32_t)strtoul(value, NULL, 10);
    } else if (strcmp(name, "--theme") == 0) {
        options->theme = strcmp(value, "material") == 0 ? JUI_THEME_ID_MATERIAL : JUI_THEME_ID_ANT;
    } else {
        return replay_option(name, value);
    }
    return true;
}

static void choose_upload(void) {
    static const char actions[] = "/actions";
    struct app_options *options = &app.options;
    size_t length = strlen(options->action_url);
    bool derived = options->upload == NULL && length >= sizeof actions - 1 && length < sizeof app.upload_url &&
                   strcmp(options->action_url + length - (sizeof actions - 1), actions) == 0;
    if (derived) {
        int written = snprintf(app.upload_url, sizeof app.upload_url, "%.*s/replay", (int)(length - (sizeof actions - 1)), options->action_url);
        options->upload = written > 0 && written < (int)sizeof app.upload_url ? app.upload_url : NULL;
    }
    options->upload = options->upload != NULL && strcmp(options->upload, "none") == 0 ? NULL : options->upload;
}

static bool parse(int argc, char **argv) {
    app.options = (struct app_options){"http://127.0.0.1:8040/gallery.jsonl", "http://127.0.0.1:8040/gallery/actions", NULL, NULL, NULL, NULL, NULL,
                                       NULL, NULL, 0, JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT};
    for (int index = 1; index < argc; index++) {
        if (!option(argc, argv, &index)) {
            return false;
        }
    }
    choose_upload();
    return app.options.script == NULL || app_script_open(app.options.script);
}

static bool start(void) {
    ClientConfig config = {app.options.stream_url, app.options.action_url, {app.options.theme, app.options.mode, JUI_THEME_DENSITY_COMFORTABLE}};
    if (!client_open(&config)) {
        fprintf(stderr, "jui: the agent URL or the theme was refused\n");
        return false;
    }
    if (!app_fonts_load(&app) || !app_chrome_open(&app)) {
        return false;
    }
    linux_input_open(&app.input);
    access_reset(&app.access);
    const char *bridge = getenv("NO_AT_BRIDGE");
    if ((bridge == NULL || strcmp(bridge, "1") != 0) && atspi_open(getenv("DBUS_SESSION_BUS_ADDRESS"))) {
        fprintf(stderr, "jui: AT-SPI on the accessibility bus\n");
    }
    app.window = wayland_open("JUI");
    if (app.window == NULL) {
        fprintf(stderr, "jui: no Wayland compositor answered (WAYLAND_DISPLAY, XDG_RUNTIME_DIR)\n");
        return false;
    }
    return true;
}

static void report(uint32_t messages) {
    ClientReport seen = client_report();
    fprintf(stderr, "jui: %u frames, last %dx%d at %u/120, %s, title glyphs missing %u, frame parts up to %u\n", app.frames, app.size.buffer_width,
            app.size.buffer_height, app.size.scale, app.cpu ? "CPU rasteriser" : "Vulkan", app.chrome.missing, app_parts_most());
    fprintf(stderr, "jui: agent sessions %u, records applied %u, refused %u, actions sent %u, failed %u, digest %016llx, validation %u\n",
            seen.transport.sessions, seen.driver.applied, seen.driver.refused, seen.transport.actions_sent, seen.transport.actions_failed,
            (unsigned long long)seen.digest, messages);
    fprintf(stderr, "jui: clipboard copies %u, pastes %u, files saved %u\n", app.copies, app.pastes, app.save.saved);
}

int main(int argc, char **argv) {
    if (!parse(argc, argv)) {
        fputs(usage, stderr);
        return 2;
    }
    app_pin_lavapipe();
    signal(SIGUSR1, want_upload);
    if (!start()) {
        return 1;
    }
    app.running = true;
    app.dirty = true;
    app.cpu = getenv("JUI_RASTER") != NULL && strcmp(getenv("JUI_RASTER"), "cpu") == 0;
    app.downloads[0] = native_save_folder(getenv("XDG_DOWNLOAD_DIR"), getenv("HOME"), app.downloads, sizeof app.downloads) ? app.downloads[0] : 0;
    run();
    uint32_t messages = app_render_stop();
    report(messages);
    bool uploaded = app.options.upload == NULL || app_upload_replay(app.options.upload);
    bool timed = app.options.timing == NULL || app_timing_write(app.options.timing);
    client_close();
    atspi_close();
    wayland_close(app.window);
    bool short_run = app.options.frame_limit > 0 && app.frames < app.options.frame_limit;
    bool failed = messages > 0 || short_run || app.chrome.missing > 0 || !uploaded || !timed;
    return failed || app_script_failed() || !app_script_done() ? 1 : 0;
}

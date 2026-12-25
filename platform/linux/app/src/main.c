#define _GNU_SOURCE 1

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "app.h"
#include "exit_code.h"
#include "platform/linux/atspi/atspi.h"
#include "platform/linux/atspi/portal.h"
#include "platform/linux/wayland/open/xkb_open.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    micros = 1000000,
    nanos_per_micro = 1000,
    nanos_per_milli = 1000000,
    millis = 1000,
    pixel_bytes = 4,
    red = 0,
    blue = 2,
    script_wait_ms = 20,
    poll_extra = 4,
    stop_backstop_ms = 800
};

static struct app_state app;
static volatile sig_atomic_t upload_wanted;
static volatile sig_atomic_t stop_wanted;
static volatile sig_atomic_t decided_exit_code = launch_exit_ok;
static int stop_pipe[2] = {-1, -1};
static timer_t stop_timer;
static bool stop_timer_ready;
static bool upload_skip_noted;

static void record_exit_code(int32_t code) {
    decided_exit_code = (sig_atomic_t)exit_code_pick((int32_t)decided_exit_code, code, stop_wanted != 0);
}

static void want_upload(int signal_number) {
    upload_wanted = signal_number;
}

static void want_stop(int signal_number) {
    int saved = errno;
    bool first = stop_wanted == 0;
    stop_wanted = signal_number;
    if (first) {
        uint8_t byte = 1;
        if (stop_pipe[1] >= 0) {
            ssize_t written = write(stop_pipe[1], &byte, sizeof byte);
            (void)written;
        }
        if (stop_timer_ready) {
            struct itimerspec once = {{0, 0}, {0, (long)stop_backstop_ms * nanos_per_milli}};
            (void)timer_settime(stop_timer, 0, &once, NULL);
        }
    }
    errno = saved;
}

static void stop_now(int signal_number) {
    (void)signal_number;
    _exit((int)decided_exit_code);
}

static void install_timer(void) {
    struct sigevent event;
    memset(&event, 0, sizeof event);
    event.sigev_notify = SIGEV_SIGNAL;
    event.sigev_signo = SIGALRM;
    stop_timer_ready = timer_create(CLOCK_MONOTONIC, &event, &stop_timer) == 0;
    if (!stop_timer_ready) {
        fprintf(stderr, "jui: no SIGTERM backstop timer\n");
    }
}

static void install_handler(int signal_number, sighandler_t handler, int flags) {
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = handler;
    action.sa_flags = flags;
    (void)sigaction(signal_number, &action, NULL);
}

static void install_stop(int signal_number) {
    struct sigaction before;
    memset(&before, 0, sizeof before);
    if (sigaction(signal_number, NULL, &before) == 0 && before.sa_handler == SIG_IGN) {
        return;
    }
    install_handler(signal_number, want_stop, 0);
}

static void install_signals(void) {
    if (pipe2(stop_pipe, O_NONBLOCK | O_CLOEXEC) != 0) {
        stop_pipe[0] = -1;
        stop_pipe[1] = -1;
    }
    install_timer();
    (void)signal(SIGPIPE, SIG_IGN);
    install_handler(SIGUSR1, want_upload, SA_RESTART);
    install_handler(SIGTERM, want_stop, 0);
    install_stop(SIGINT);
    install_stop(SIGHUP);
    install_handler(SIGALRM, stop_now, 0);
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
    struct app_status_place place = {app_title_pixels(&app), app.size.buffer_width, app_status_pixels(&app)};
    (void)app_status_follow_access(&app.access, app.status.phase, place);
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
    if (app_fallback_step(&app)) {
        app_present(&app, pixels);
    }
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
    app.moved = false;
    app.frames++;
}

static void next_frame(void) {
    if (app.dirty || app.again || !client_still(app.now, app.wall)) {
        draw_frame();
    } else {
        app.moved = false;
        follow_access();
    }
    app.again = client_next_at(true) <= app.now;
    app_cursor(&app);
    app_secret(&app);
}

static bool frame_wanted(void) {
    return (app.dirty || app.again || app.moved) && wayland_ready(app.window);
}

static int32_t wait_until(int32_t wait, uint64_t limit) {
    if (limit == 0) {
        return wait;
    }
    uint64_t left = limit > app.now ? (limit - app.now) / millis + 1 : 0;
    return wait < 0 || (uint64_t)wait > left ? (int32_t)left : wait;
}

static int32_t wait_ms(bool scripted) {
    int32_t wait = wayland_wait_ms(app.window);
    uint64_t wake = client_next_at(wayland_ready(app.window));
    if (wake != UINT64_MAX) {
        uint64_t left = wake > app.now ? (wake - app.now) / millis + 1 : 0;
        wait = wait < 0 || (uint64_t)wait > left ? (int32_t)(left < INT32_MAX ? left : INT32_MAX) : wait;
    }
    if (app.hold.until != 0) {
        uint64_t left = app.hold.until > app.now ? (app.hold.until - app.now) / millis + 1 : 0;
        wait = wait < 0 || (uint64_t)wait > left ? (int32_t)left : wait;
    }
    wait = wait_until(wait, portal_deadline());
    wait = wait_until(wait, atspi_deadline());
    wait = app_status_wait(wait, app.disconnected);
    wait = frame_wanted() ? 0 : wait;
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

static bool accessibility_free(void) {
    enum app_hold_step next = app_hold_next(&app.hold, &app.access, !app.dirty && !app.again, app.now);
    if (next == app_hold_type) {
        app_set_text(&app, app.hold.text, app.hold.length);
        app_hold_typed(&app.hold, app.now);
        app.dirty = true;
    }
    return next == app_hold_free;
}

static void take_request(const AtspiRequest *request) {
    if (app_hold_take(&app.hold, request, &app.access, app.now)) {
        uint32_t action = request->action == records_a11y_set_value ? records_a11y_focus : records_a11y_activate;
        app_activate(&app, request->identity, action);
        app.dirty = true;
    }
}

static const char *window_name(void) {
    return app.launch.title != NULL ? app.launch.title : "JUI";
}

static void serve_accessibility(void) {
    AtspiPlace place = {0, app_title_pixels(&app), app.size.scale, window_name()};
    atspi_reaches(client_access_reaches);
    while (accessibility_free()) {
        AtspiRequest request = atspi_step(&app.access, place, true);
        if (request.action == 0) {
            return;
        }
        take_request(&request);
    }
    (void)atspi_step(&app.access, place, false);
}

static void wait_events(struct pollfd *watched, uint32_t count, int32_t delay_ms) {
    (void)poll(watched, count, delay_ms);
}

static const char *stop_name(void) {
    if (stop_wanted == SIGINT) {
        return "SIGINT";
    }
    return stop_wanted == SIGHUP ? "SIGHUP" : "SIGTERM";
}

static bool skip_upload(void) {
    if (stop_wanted == 0) {
        return false;
    }
    if (app.options.upload != NULL && !upload_skip_noted) {
        upload_skip_noted = true;
        fprintf(stderr, "jui: replay upload skipped (%s)\n", stop_name());
    }
    return true;
}

static void open_links(void) {
    portal_drain(app.now, (PortalQueue){client_link, client_link_taken});
}

static void step(bool scripted) {
    struct pollfd watched[poll_extra + client_poll_count] = {
        {wayland_fd(app.window), POLLIN, 0},
        {app.hold.until != 0 ? -1 : atspi_descriptor(), POLLIN, 0},
        {stop_pipe[0], POLLIN, 0},
        {portal_descriptor(), portal_events(), 0},
    };
    uint32_t count = poll_extra + client_descriptors(watched + poll_extra, client_poll_count);
    wait_events(watched, count, wait_ms(scripted));
    if (stop_wanted != 0) {
        app.running = false;
        return;
    }
    app.running = wayland_dispatch(app.window, 0) && app.running;
    app.now = clock_micros(CLOCK_MONOTONIC);
    app.wall = clock_micros(CLOCK_REALTIME) / millis;
    take_input();
    app.dirty = client_step(app.now, app.wall) || app.dirty;
    app_status_sync(&app);
    if (frame_wanted()) {
        next_frame();
    }
    atspi_reopen(app.now);
    serve_accessibility();
    open_links();
    app_clipboard(&app);
    app.dirty = app_script_step(&app) || app.dirty;
    if (app_script_failed()) {
        record_exit_code(launch_exit_check_failed);
    }
    if (upload_wanted != 0) {
        upload_wanted = 0;
        if (!skip_upload()) {
            (void)app_upload_replay(app.options.upload);
        }
    }
}

static void watch_transport(void) {
    ClientReport seen = client_report();
    app.watch = launch_watch(&app.launch, &seen.transport);
    if (app.watch.stop) {
        bool error = app.watch.code == launch_exit_connect_failed || app.watch.code == launch_exit_disconnected;
        if (error) {
            record_exit_code(app.watch.code);
        }
        app.running = false;
    }
}

static void run(void) {
    while (app.running && stop_wanted == 0 && !wayland_closed(app.window)) {
        bool scripted = !app_script_done();
        step(scripted);
        if (stop_wanted != 0) {
            break;
        }
        watch_transport();
        bool counted = app.options.frame_limit > 0 && app.frames >= app.options.frame_limit;
        app.running = app.running && !counted && !(app.options.script != NULL && app_script_done());
        app.dirty = app.dirty || (app.options.frame_limit > 0 && !scripted);
    }
}

static void apply_launch_options(void) {
    app.options = (struct app_options){
        app.launch.stream_url,
        app.launch.action_url,
        app.launch.fonts,
        app.launch.script,
        app.launch.shot,
        NULL,
        NULL,
        app.launch.upload,
        app.launch.timing,
        app.launch.frame_limit,
        app.launch.theme,
        app.launch.mode,
    };
}

static bool parse(int argc, char **argv) {
    if (!launch_parse(&app.launch, argc, argv)) {
        return false;
    }
    apply_launch_options();
    return app.options.script == NULL || app_script_open(app.options.script);
}

static bool start(LaunchOutcome *outcome) {
    ClientConfig config = {app.options.stream_url, app.options.action_url, {app.options.theme, app.options.mode, JUI_THEME_DENSITY_COMFORTABLE}};
    if (!client_open(&config)) {
        fprintf(stderr, "jui: the agent URL or the theme was refused\n");
        outcome->url_refused = true;
        record_exit_code(launch_exit_bad_args);
        return false;
    }
    if (!app_fonts_load(&app) || !app_chrome_open(&app)) {
        outcome->setup_failed = true;
        record_exit_code(launch_exit_setup_failed);
        return false;
    }
    if (!app_chrome_holds(&app, app.launch.title)) {
        fprintf(stderr, "jui: the title has more different letters than the title bar can hold\n");
        outcome->bad_arguments = true;
        record_exit_code(launch_exit_bad_args);
        return false;
    }
    linux_input_open(&app.input);
    access_reset(&app.access);
    const char *bridge = getenv("NO_AT_BRIDGE");
    if ((bridge == NULL || strcmp(bridge, "1") != 0) && atspi_open(getenv("DBUS_SESSION_BUS_ADDRESS"))) {
        fprintf(stderr, "jui: AT-SPI on the accessibility bus\n");
    }
    portal_open(getenv("DBUS_SESSION_BUS_ADDRESS"));
    app.window = wayland_open(window_name());
    if (app.window == NULL) {
        fprintf(stderr, "jui: no Wayland compositor answered (WAYLAND_DISPLAY, XDG_RUNTIME_DIR)\n");
        outcome->setup_failed = true;
        record_exit_code(launch_exit_setup_failed);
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

static void close_handles(void) {
    client_close();
    atspi_close();
    portal_close();
    wayland_close(app.window);
    if (stop_pipe[0] >= 0) {
        close(stop_pipe[0]);
        close(stop_pipe[1]);
    }
    if (stop_timer_ready) {
        (void)timer_delete(stop_timer);
        stop_timer_ready = false;
    }
}

static void record_pre_upload(LaunchOutcome *outcome, uint32_t messages) {
    outcome->watch = app.watch;
    outcome->short_run = app.options.frame_limit > 0 && app.frames < app.options.frame_limit;
    outcome->script_failed = app_script_failed();
    outcome->script_incomplete = !app_script_done();
    outcome->missing_glyphs = app.chrome.missing;
    outcome->validation_messages = messages;
    record_exit_code(launch_exit_code(outcome));
}

static int32_t finish_run(LaunchOutcome *outcome) {
    uint32_t messages = app_render_stop();
    report(messages);
    record_pre_upload(outcome, messages);
    bool uploaded = app.options.upload == NULL || skip_upload() || app_upload_replay(app.options.upload);
    bool timed = app.options.timing == NULL || app_timing_write(app.options.timing);
    close_handles();
    if (stop_wanted != 0) {
        return (int32_t)decided_exit_code;
    }
    outcome->timing_failed = !timed;
    outcome->upload_failed = !uploaded;
    int32_t code = launch_exit_code(outcome);
    record_exit_code(code);
    return code;
}

static void load_libraries(void) {
    app_pin_lavapipe();
    if (!xkb_open()) {
        fprintf(stderr, "jui: no libxkbcommon.so.0, the keyboard is off\n");
    }
}

int main(int argc, char **argv) {
    install_signals();
    LaunchOutcome outcome;
    memset(&outcome, 0, sizeof outcome);
    if (!parse(argc, argv)) {
        fputs(launch_usage, stderr);
        outcome.bad_arguments = true;
        record_exit_code(launch_exit_bad_args);
        return (int32_t)decided_exit_code;
    }
    load_libraries();
    if (!start(&outcome)) {
        return (int32_t)decided_exit_code;
    }
    app.running = true;
    app.dirty = true;
    app.cpu = getenv("JUI_RASTER") != NULL && strcmp(getenv("JUI_RASTER"), "cpu") == 0;
    app.downloads[0] = native_save_folder(getenv("XDG_DOWNLOAD_DIR"), getenv("HOME"), app.downloads, sizeof app.downloads) ? app.downloads[0] : 0;
    run();
    return finish_run(&outcome);
}

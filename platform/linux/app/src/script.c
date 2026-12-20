#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "core/sdk/sdk.h"

enum { script_bytes = 16384, deadline_micros = 30000000, key_pair = 2, keysym_space = 0x20, wheel_line = 640, wheel_lines_most = 100 };

struct script_state {
    char text[script_bytes];
    uint32_t length;
    uint32_t offset;
    uint32_t line;
    uint64_t deadline;
    bool loaded;
    bool done;
    bool failed;
    bool shot_taken;
    uint32_t marked_actions;
    uint32_t marked_applied;
    uint32_t marked_frames;
    char command[app_line_bytes];
    char argument[app_line_bytes];
    struct wayland_size before;
};

static struct script_state script;

static const struct {
    const char *name;
    uint32_t keysym;
} key_names[] = {
    {"Tab", 0xff09}, {"Return", 0xff0d}, {"BackSpace", 0xff08}, {"Left", 0xff51}, {"Right", 0xff53}, {"Up", 0xff52},
    {"Down", 0xff54}, {"Home", 0xff50}, {"End", 0xff57}, {"Delete", 0xffff}, {"Escape", 0xff1b}, {"space", keysym_space},
};

bool app_script_open(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    size_t read = fread(script.text, 1, script_bytes - 1, file);
    bool whole = feof(file) != 0;
    fclose(file);
    script.text[read] = 0;
    script.length = (uint32_t)read;
    script.loaded = whole;
    return whole;
}

bool app_script_done(void) {
    return !script.loaded || script.done;
}

bool app_script_failed(void) {
    return script.failed;
}

static bool next_line(void) {
    while (script.offset < script.length) {
        char *start = script.text + script.offset;
        char *end = memchr(start, '\n', script.length - script.offset);
        uint32_t length = end != NULL ? (uint32_t)(end - start) : script.length - script.offset;
        script.offset += length + 1;
        script.line++;
        if (length == 0 || start[0] == '#' || length >= app_line_bytes) {
            continue;
        }
        char *space = memchr(start, ' ', length);
        uint32_t head = space != NULL ? (uint32_t)(space - start) : length;
        memcpy(script.command, start, head);
        script.command[head] = 0;
        uint32_t rest = space != NULL ? length - head - 1 : 0;
        memcpy(script.argument, start + head + (space != NULL ? 1 : 0), rest);
        script.argument[rest] = 0;
        return true;
    }
    return false;
}

static void fail(const struct app_state *app, const char *why) {
    fprintf(stderr, "script: line %u: %s %s: %s\n", script.line, script.command, script.argument, why);
    for (uint32_t i = 0; i < app->access.count; i++) {
        const AccessNode *node = &app->access.nodes[i];
        fprintf(stderr, "script:   node %u role %u flags %x at %d,%d %dx%d name \"%s\" value \"%s\"\n", node->identity, node->role, node->flags, node->left, node->top, node->width,
                node->height, access_name(&app->access, node), access_value(&app->access, node));
    }
    script.failed = true;
    script.done = true;
}

static int32_t logical(const struct app_state *app, int32_t device) {
    return (int32_t)((int64_t)device * app_subpixel * app_scale_unit / (int64_t)app->size.scale);
}

static void mark(void) {
    ClientReport report = client_report();
    script.marked_actions = report.transport.actions_sent;
    script.marked_applied = report.driver.applied;
}

static bool answered(const struct app_state *app) {
    ClientReport report = client_report();
    bool applied = report.transport.actions_sent > script.marked_actions && report.driver.applied > script.marked_applied;
    return applied && !app->dirty && !app->again;
}

static void tap(struct app_state *app, const AccessNode *node) {
    mark();
    int32_t across = logical(app, node->left + node->width / 2);
    int32_t down = logical(app, node->top + node->height / 2) + app_title_height * app_subpixel;
    struct wayland_input move = {.kind = wayland_input_move, .across = across, .down = down};
    struct wayland_input press = {.kind = wayland_input_button, .across = across, .down = down, .button = linux_input_left_button, .pressed = true};
    struct wayland_input release = press;
    release.pressed = false;
    app_input(app, &move);
    app_input(app, &press);
    app_input(app, &release);
}

static bool wheel(struct app_state *app) {
    char *end = NULL;
    long lines = strtol(script.argument, &end, 10);
    if (end == script.argument || *end != 0 || lines == 0 || lines < -wheel_lines_most || lines > wheel_lines_most) {
        return false;
    }
    int32_t across = app->size.width / 2 * app_subpixel;
    int32_t down = app->size.height / 2 * app_subpixel;
    struct wayland_input move = {.kind = wayland_input_move, .across = across, .down = down};
    struct wayland_input scroll = {.kind = wayland_input_scroll, .across = across, .down = down, .caret = (int32_t)lines * wheel_line};
    app_input(app, &move);
    app_input(app, &scroll);
    app->dirty = true;
    return true;
}

static bool type(struct app_state *app) {
    struct wayland_input text = {.kind = wayland_input_text};
    size_t length = strlen(script.argument);
    if (length >= sizeof text.text) {
        return false;
    }
    memcpy(text.text, script.argument, length + 1);
    text.length = (uint32_t)length;
    text.caret = (int32_t)length;
    app_input(app, &text);
    return true;
}

static uint32_t keysym_of(const char *name) {
    for (size_t i = 0; i < sizeof key_names / sizeof key_names[0]; i++) {
        if (strcmp(name, key_names[i].name) == 0) {
            return key_names[i].keysym;
        }
    }
    bool letter = name[0] >= 'a' && name[0] <= 'z' && name[1] == 0;
    return letter ? (uint32_t)name[0] : 0;
}

static bool key(struct app_state *app) {
    static const char control[] = "Control+";
    bool held = strncmp(script.argument, control, sizeof control - 1) == 0;
    uint32_t keysym = keysym_of(script.argument + (held ? sizeof control - 1 : 0));
    if (keysym == 0) {
        return false;
    }
    struct wayland_input press = {.kind = wayland_input_key, .pressed = true, .keysym = keysym};
    press.modifiers = held ? wayland_control : 0;
    press.length = keysym == keysym_space ? 1u : 0u;
    press.text[0] = keysym == keysym_space ? ' ' : 0;
    app_input(app, &press);
    press.pressed = false;
    app_input(app, &press);
    return true;
}

static bool value_matches(const struct app_state *app) {
    char *space = strstr(script.argument, " =");
    if (space == NULL) {
        return false;
    }
    const char *wanted = space[2] == ' ' ? space + 3 : space + 2;
    *space = 0;
    const AccessNode *node = access_named(&app->access, script.argument, false);
    bool same = node != NULL && strcmp(access_value(&app->access, node), wanted) == 0;
    *space = ' ';
    return same;
}

static bool waiting(const struct app_state *app) {
    if (strcmp(script.command, "wait") == 0) {
        return access_named(&app->access, script.argument, true) == NULL;
    }
    if (strcmp(script.command, "tap") == 0) {
        return access_named(&app->access, script.argument, false) == NULL;
    }
    if (strcmp(script.command, "value") == 0) {
        return !value_matches(app);
    }
    if (strcmp(script.command, "pasteable") == 0) {
        return !wayland_pasteable(app->window);
    }
    if (strcmp(script.command, "answered") == 0) {
        return !answered(app);
    }
    if (strcmp(script.command, "drawn") == 0) {
        return app->frames == script.marked_frames && (app->dirty || app->again);
    }
    if (strcmp(script.command, "resized") == 0) {
        return app->size.buffer_width == script.before.buffer_width && app->size.buffer_height == script.before.buffer_height;
    }
    return strcmp(script.command, "shot") == 0 && !script.shot_taken;
}

static bool act(struct app_state *app) {
    if (strcmp(script.command, "tap") == 0) {
        tap(app, access_named(&app->access, script.argument, false));
        return true;
    }
    if (strcmp(script.command, "type") == 0) {
        return type(app);
    }
    if (strcmp(script.command, "key") == 0) {
        return key(app);
    }
    if (strcmp(script.command, "wheel") == 0) {
        return wheel(app);
    }
    if (strcmp(script.command, "upload") == 0) {
        return app_upload_replay(app->options.upload);
    }
    if (strcmp(script.command, "maximize") == 0) {
        script.before = app->size;
        wayland_toggle_maximized(app->window);
        return true;
    }
    script.done = script.done || strcmp(script.command, "quit") == 0;
    bool waits = strcmp(script.command, "pasteable") == 0 || strcmp(script.command, "resized") == 0 || strcmp(script.command, "drawn") == 0;
    return waits || strcmp(script.command, "wait") == 0 || strcmp(script.command, "value") == 0 || strcmp(script.command, "shot") == 0 ||
           strcmp(script.command, "answered") == 0 || strcmp(script.command, "quit") == 0;
}

static bool begin_next(struct app_state *app) {
    if (!next_line()) {
        script.done = true;
        return false;
    }
    script.deadline = app->now + deadline_micros;
    script.shot_taken = false;
    script.marked_frames = app->frames;
    return true;
}

bool app_script_step(struct app_state *app) {
    if (!script.loaded || script.done || (script.command[0] == 0 && !begin_next(app))) {
        return false;
    }
    while (!script.done) {
        if (waiting(app)) {
            if (app->now > script.deadline) {
                fail(app, "timed out");
            }
            return strcmp(script.command, "shot") == 0;
        }
        if (!act(app)) {
            fail(app, "unknown command or argument");
            return false;
        }
        script.command[0] = 0;
        if (script.done || !begin_next(app)) {
            return false;
        }
    }
    return false;
}

void app_script_capture(const struct app_state *app, const uint8_t *pixels) {
    bool named = script.argument[0] != 0 || app->options.shot != NULL;
    if (script.loaded && !script.done && strcmp(script.command, "shot") == 0 && !app->again && named) {
        app_save(script.argument[0] != 0 ? script.argument : app->options.shot, pixels, app->size);
        script.shot_taken = true;
    }
}

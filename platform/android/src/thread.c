#include <pthread.h>
#include <stddef.h>
#include <string.h>

#include "internal.h"
#include "platform/android/cpu/cpu.h"
#include "platform/native/driver/driver.h"

struct shared_state {
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pthread_cond_t handled_signal;
    struct lifecycle_mailbox mailbox;
    struct input_inbox inbox;
    ANativeWindow *incoming;
    pthread_t thread;
    uint32_t posted;
    uint32_t taken;
    uint32_t handled;
    uint32_t density;
    uint32_t edits;
    struct android_content content;
    bool running;
    bool input_pending;
    bool viewport_due;
};

struct worker_state {
    struct lifecycle_state state;
    ANativeWindow *held;
    const struct render_list *drawn;
    struct android_touch touch;
    struct android_origin origin;
    uint32_t epoch;
    uint32_t frames;
    uint32_t edits;
    bool again;
    bool demo;
};

static struct shared_state shared = {.lock = PTHREAD_MUTEX_INITIALIZER, .wake = PTHREAD_COND_INITIALIZER, .handled_signal = PTHREAD_COND_INITIALIZER};
static struct worker_state worker;

static void lock(void) {
    if (pthread_mutex_lock(&shared.lock) != 0) {
        android_note("mutex lock failed", 0, 0);
    }
}

static void unlock(void) {
    if (pthread_mutex_unlock(&shared.lock) != 0) {
        android_note("mutex unlock failed", 0, 0);
    }
}

static void wait_on(pthread_cond_t *condition) {
    if (pthread_cond_wait(condition, &shared.lock) != 0) {
        android_note("condition wait failed", 0, 0);
    }
}

static void post_locked(const struct lifecycle_event *event) {
    while (shared.running && shared.mailbox.count >= lifecycle_mailbox_cap) {
        wait_on(&shared.handled_signal);
    }
    if (shared.running && lifecycle_post(&shared.mailbox, event)) {
        shared.posted++;
        (void)pthread_cond_signal(&shared.wake);
    }
}

void android_thread_post(uint32_t kind, uint32_t width, uint32_t height) {
    struct lifecycle_event event = {kind, width, height};
    lock();
    post_locked(&event);
    unlock();
}

void android_thread_post_window(ANativeWindow *window) {
    int32_t width = ANativeWindow_getWidth(window);
    int32_t height = ANativeWindow_getHeight(window);
    struct lifecycle_event event = {lifecycle_window_made, width > 0 ? (uint32_t)width : 0u, height > 0 ? (uint32_t)height : 0u};
    ANativeWindow_acquire(window);
    lock();
    while (shared.running && shared.incoming != NULL) {
        wait_on(&shared.handled_signal);
    }
    shared.incoming = window;
    post_locked(&event);
    unlock();
}

void android_thread_wait(void) {
    lock();
    uint32_t target = shared.posted;
    while (shared.running && shared.handled < target) {
        wait_on(&shared.handled_signal);
    }
    unlock();
}

void android_thread_set_density(uint32_t density) {
    lock();
    shared.density = density;
    unlock();
}

struct input_inbox *android_inbox_open(void) {
    lock();
    return &shared.inbox;
}

void android_inbox_close(bool wrote) {
    struct lifecycle_event event = {lifecycle_redraw, 0, 0};
    if (wrote && !shared.input_pending) {
        shared.input_pending = true;
        post_locked(&event);
    }
    unlock();
}

void android_inbox_close_edit(bool wrote) {
    shared.edits++;
    android_inbox_close(wrote);
}

uint32_t android_thread_edits(void) {
    return worker.edits;
}

void android_thread_wake(void) {
    struct lifecycle_event event = {lifecycle_redraw, 0, 0};
    lock();
    if (!shared.input_pending) {
        shared.input_pending = true;
        post_locked(&event);
    }
    unlock();
}

static bool take(struct lifecycle_event *event, bool block) {
    lock();
    while (block && shared.mailbox.count == 0) {
        wait_on(&shared.wake);
    }
    bool got = lifecycle_take(&shared.mailbox, event);
    shared.taken += got ? 1u : 0u;
    unlock();
    return got;
}

static void mark_handled(void) {
    lock();
    shared.handled = shared.taken;
    (void)pthread_cond_broadcast(&shared.handled_signal);
    unlock();
}

static void drop_window(void) {
    if (worker.held != NULL) {
        ANativeWindow_release(worker.held);
        worker.held = NULL;
    }
}

static void adopt_window(void) {
    drop_window();
    lock();
    worker.held = shared.incoming;
    shared.incoming = NULL;
    (void)pthread_cond_broadcast(&shared.handled_signal);
    unlock();
}

void android_thread_set_content(const struct android_content *content) {
    struct lifecycle_event event = {lifecycle_redraw, 0, 0};
    lock();
    shared.content = *content;
    shared.viewport_due = true;
    post_locked(&event);
    unlock();
}

static struct android_content content_area(void) {
    struct android_content margins = shared.content;
    uint32_t width = worker.state.width;
    uint32_t height = worker.state.height;
    uint32_t right = margins.right < width ? width - margins.right : 0u;
    uint32_t bottom = margins.bottom < height ? height - margins.bottom : 0u;
    bottom = margins.floor > 0 && margins.floor < bottom ? margins.floor : bottom;
    if (margins.left >= right || margins.top >= bottom) {
        return (struct android_content){0, 0, width, height, height};
    }
    return (struct android_content){margins.left, margins.top, right, bottom, bottom};
}

static void write_viewport(void) {
    lock();
    struct android_content area = content_area();
    struct input_viewport viewport = {android_now_micros(), area.right - area.left, area.bottom - area.top, shared.density};
    worker.origin = (struct android_origin){area.left, area.top};
    shared.viewport_due = false;
    if (!input_write_viewport(&shared.inbox, &viewport)) {
        android_note("viewport record dropped", viewport.width, viewport.height);
    }
    unlock();
    android_note("viewport at, across and down", area.left, area.top);
}

static void open_atlas(void) {
    uint32_t epoch = present_epoch();
    if (epoch == worker.epoch) {
        return;
    }
    worker.epoch = epoch;
    if (!worker.demo) {
        frame_atlas(present_vulkan());
    }
}

static void attach(void) {
    struct render_atlas view = text_atlas_view(driver_text_atlas());
    struct render_atlas texels = {worker.demo ? view.texels : NULL, driver_atlas_side, driver_atlas_side};
    if (worker.held == NULL || !present_attach(worker.held, worker.state.width, worker.state.height, &texels)) {
        android_note("surface attach failed", worker.state.width, worker.state.height);
        return;
    }
    open_atlas();
    write_viewport();
    android_note("surface attached", worker.state.width, worker.state.height);
}

static uint32_t perform(const struct lifecycle_event *event) {
    uint32_t orders = lifecycle_apply(&worker.state, event);
    if ((orders & lifecycle_order_release) != 0) {
        present_release();
        android_note("surface released", worker.state.attaches, worker.state.releases);
    }
    if (event->kind == lifecycle_window_made) {
        adopt_window();
    } else if (event->kind == lifecycle_window_lost || event->kind == lifecycle_finished) {
        drop_window();
    }
    if ((orders & lifecycle_order_attach) != 0) {
        attach();
    }
    return orders & (lifecycle_order_draw | lifecycle_order_quit);
}

static void read_pointer(const uint8_t *record, uint32_t length) {
    RecordsPointer pointer;
    if (length < sizeof pointer) {
        return;
    }
    memcpy(&pointer, record, sizeof pointer);
    worker.touch.seen = true;
    worker.touch.pressed = pointer.phase == records_pointer_down || (pointer.phase == records_pointer_move && pointer.buttons != 0);
    worker.touch.across = (float)pointer.pos_x / (float)input_subpixels;
    worker.touch.down = (float)pointer.pos_y / (float)input_subpixels;
    if (pointer.phase == records_pointer_up) {
        android_ime_request(true);
    }
}

static bool tell_text(const uint8_t *record, uint32_t length, RecordsText *text) {
    RecordsHeader header;
    memcpy(&header, record, sizeof header);
    if (header.kind != records_kind_text || length < sizeof *text) {
        return false;
    }
    memcpy(text, record, sizeof *text);
    bool inside = text->text.offset <= length && text->text.length <= length - text->text.offset;
    android_note_text("text record", record + (inside ? text->text.offset : 0u), inside ? text->text.length : 0u, text->phase);
    android_note("text cursor", text->cursor_start, text->cursor_end);
    return true;
}

static void read_text(const uint8_t *record, uint32_t length) {
    RecordsText text;
    if (!tell_text(record, length, &text)) {
        return;
    }
    bool inside = text.text.offset <= length && text.text.length <= length - text.text.offset;
    uint32_t shown = inside ? text.text.length : 0u;
    struct input_text typed = {text.time, text.phase, text.cursor_start, text.cursor_end, record + (inside ? text.text.offset : 0u), shown};
    demo_type(&typed);
}

static void read_demo(const uint8_t *record, uint32_t length) {
    RecordsHeader header;
    memcpy(&header, record, sizeof header);
    if (header.kind == records_kind_pointer) {
        read_pointer(record, length);
    } else if (header.kind == records_kind_text) {
        read_text(record, length);
    }
}

static void shift_pointer(uint8_t *record, uint32_t length) {
    RecordsPointer pointer;
    RecordsHeader header;
    memcpy(&header, record, sizeof header);
    if (header.kind != records_kind_pointer || length < sizeof pointer) {
        return;
    }
    memcpy(&pointer, record, sizeof pointer);
    pointer.pos_x -= (int32_t)(worker.origin.left * input_subpixels);
    pointer.pos_y -= (int32_t)(worker.origin.top * input_subpixels);
    memcpy(record, &pointer, sizeof pointer);
}

static void consume_inbox(void) {
    lock();
    uint32_t used = input_inbox_used(&shared.inbox);
    for (uint32_t offset = 0; offset < used;) {
        uint32_t length = records_check(shared.inbox.bytes + offset, used - offset);
        if (length == 0) {
            break;
        }
        shift_pointer(shared.inbox.bytes + offset, length);
        if (worker.demo) {
            read_demo(shared.inbox.bytes + offset, length);
        } else {
            RecordsText text;
            (void)tell_text(shared.inbox.bytes + offset, length, &text);
            driver_input(shared.inbox.bytes + offset, length);
        }
        worker.touch.records++;
        offset += length;
    }
    input_inbox_reset(&shared.inbox, shared.inbox.sequence);
    worker.edits = shared.edits;
    shared.input_pending = false;
    unlock();
}

static uint32_t density(void) {
    lock();
    uint32_t value = shared.density;
    unlock();
    return value;
}

static void build_demo(const struct render_atlas *atlas) {
    struct android_content area = content_area();
    struct render_surface surface = {area.right - area.left, area.bottom - area.top, atlas->width, atlas->height};
    struct render_list *list = driver_list(&surface);
    struct render_area dirty;
    demo_build(list, &worker.touch, density());
    worker.again = demo_waiting();
    worker.drawn = list;
    if (text_atlas_take_dirty(driver_text_atlas(), &dirty)) {
        present_atlas(atlas, &dirty);
    }
}

static void build(const struct render_atlas *atlas) {
    if (worker.demo) {
        build_demo(atlas);
    } else {
        worker.drawn = frame_build(&worker.again);
    }
}

static bool viewport_due(void) {
    lock();
    bool due = shared.viewport_due;
    unlock();
    return due;
}

static void draw(void) {
    struct render_atlas atlas = text_atlas_view(driver_text_atlas());
    if (viewport_due()) {
        write_viewport();
    }
    if (!worker.demo) {
        frame_begin();
    }
    consume_inbox();
    build(&atlas);
    if (!present_frame(worker.drawn, &atlas, &worker.origin)) {
        android_note("frame failed", worker.frames, worker.drawn->count);
        return;
    }
    worker.frames++;
    if ((worker.frames & (worker.frames - 1u)) == 0) {
        android_note("frames drawn", worker.frames, worker.drawn->count);
    }
}

static uint32_t drain(bool block) {
    uint32_t orders = 0;
    struct lifecycle_event event;
    while (take(&event, block)) {
        orders |= perform(&event);
        block = false;
    }
    return orders;
}

static void *render_main(void *unused) {
    (void)unused;
    bool running = true;
    while (running) {
        uint32_t orders = drain(!worker.again);
        bool wanted = (orders & lifecycle_order_draw) != 0 || worker.again;
        worker.again = false;
        if (wanted && worker.state.attached && worker.state.started) {
            draw();
        }
        running = (orders & lifecycle_order_quit) == 0;
        mark_handled();
    }
    present_stop();
    android_note("render thread done", worker.state.attaches, worker.state.releases);
    android_note("lifecycle balanced, refused", lifecycle_balanced(&worker.state) ? 1 : 0, worker.state.refused);
    return NULL;
}

static void start_content(void) {
    worker.demo = android_property_on("debug.jui.demo");
    android_note(worker.demo ? "content: the stand-in demo" : "content: the core", 0, 0);
    worker.epoch = UINT32_MAX;
    worker.origin = (struct android_origin){0};
    if (worker.demo) {
        (void)driver_atlas(cpu_texels(), driver_atlas_side);
    } else {
        frame_start();
        frame_atlas(false);
    }
}

bool android_thread_start(void) {
    lock();
    lifecycle_mailbox_reset(&shared.mailbox);
    input_inbox_reset(&shared.inbox, 0);
    shared.incoming = NULL;
    shared.posted = 0;
    shared.taken = 0;
    shared.handled = 0;
    shared.input_pending = false;
    shared.viewport_due = false;
    shared.content = (struct android_content){0};
    shared.running = true;
    unlock();
    lifecycle_reset(&worker.state);
    worker.held = NULL;
    worker.frames = 0;
    worker.again = false;
    worker.touch = (struct android_touch){0};
    start_content();
    return pthread_create(&shared.thread, NULL, render_main, NULL) == 0;
}

void android_thread_stop(void) {
    android_thread_post(lifecycle_finished, 0, 0);
    if (pthread_join(shared.thread, NULL) != 0) {
        android_note("render thread join failed", 0, 0);
    }
    lock();
    shared.running = false;
    (void)pthread_cond_broadcast(&shared.handled_signal);
    unlock();
}

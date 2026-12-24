#include <string.h>

#include "internal.h"
#include "platform/android/agent/agent.h"
#include "platform/android/cpu/cpu.h"
#include "platform/android/input/input.h"
#include "platform/native/driver/driver.h"
#include "records/records.h"
#include "theme/theme_axes.h"

_Static_assert((uint32_t)cpu_atlas_side == (uint32_t)driver_atlas_side, "the cpu texels are as wide as the driver's atlas");
_Static_assert((uint32_t)input_text_delete_surrounding == (uint32_t)records_text_delete_surrounding, "the input inbox and the driver agree on the phase");

struct frame_state {
    DriverReport seen;
    uint8_t edit[input_edit_header_bytes + jui_edit_bytes];
    bool gpu;
    bool fonts_given;
    bool fallback_given;
    bool access_more;
    uint32_t instances;
};

static struct frame_state frame;

void frame_start(void) {
    DriverTheme material = {JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE};
    if (!driver_start(&packages_of_app, material)) {
        android_note("material theme refused", 0, 0);
    }
    frame = (struct frame_state){0};
}

void frame_atlas(bool gpu) {
    frame.gpu = gpu;
    frame.fonts_given = false;
    frame.fallback_given = false;
    if (!driver_atlas(gpu ? NULL : cpu_texels(), driver_atlas_side)) {
        android_note("text atlas refused", driver_atlas_side, 0);
    }
    android_note(gpu ? "text atlas texels on the gpu, side" : "text atlas texels in cpu memory, side", driver_atlas_side, gpu ? 1 : 0);
}

void frame_begin(void) {
    driver_begin(android_now_micros(), android_wall_millis());
}

static void take_records(void) {
    uint32_t length = 0;
    const uint8_t *records = agent_records_open(&length);
    uint32_t used = driver_records(records, length);
    agent_records_close(used);
}

static bool give_fonts(void) {
    if (frame.fonts_given || !android_fonts_ready()) {
        return false;
    }
    frame.fonts_given = true;
    android_note("font chunks handed to the core, of", android_fonts_to_core(), android_chunk_count);
    android_note("icon font handed to the core", android_icons_to_core() ? 1u : 0u, 0);
    return true;
}

static bool fallback_found(void) {
    bool found = false;
    for (uint32_t index = 0; index < driver_texts() && !found; index++) {
        JuiBytes text = driver_text(index);
        found = android_fonts_fallback_found((struct text_span){text.bytes, text.length});
    }
    return found;
}

static bool give_fallback(void) {
    if (frame.fallback_given || !frame.fonts_given || !driver_text_new() || !fallback_found()) {
        return false;
    }
    frame.fallback_given = true;
    bool added = android_fonts_fallback_to_core();
    android_note(added ? "font fallback handed to the core" : "font fallback refused by the core", 0, added ? 1 : 0);
    return added;
}

static void hand_on(void) {
    for (JuiBytes bytes = driver_outgoing(); bytes.length > 0; bytes = driver_outgoing()) {
        uint32_t taken = agent_send(bytes.bytes, bytes.length);
        driver_sent(taken);
        if (taken < bytes.length) {
            return;
        }
    }
}

static bool upload_tile(const struct text_atlas_upload *tile) {
    bool uploaded = present_tile(tile);
    if (!uploaded) {
        android_note("atlas tile upload failed", tile->area.width, tile->area.height);
    }
    return uploaded;
}

static void upload_tiles(void) {
    struct text_atlas_upload tile;
    while (driver_tile(&tile)) {
        (void)upload_tile(&tile);
    }
    (void)driver_tiles_done();
}

static const struct render_list *store_parts(const struct render_list *first) {
    const struct render_list *list = first;
    uint32_t parts = driver_parts();
    for (uint32_t index = 1; index < parts && list != NULL; index++) {
        list = present_part(list) ? driver_part(index) : NULL;
    }
    if (list == NULL) {
        android_note("frame part refused, parts", parts, first->total);
    }
    return list != NULL ? list : first;
}

static void tell_access(void) {
    if (!android_access_ready()) {
        return;
    }
    uint32_t length = 0;
    const uint8_t *bytes = driver_access(&length);
    bool more = driver_access_more();
    if (length > 0) {
        android_note("accessibility update, nodes and bytes", driver_report().nodes, length);
        android_access_push(bytes, length, more);
    } else if (frame.access_more && !more) {
        android_access_push(bytes, sizeof length, false);
    }
    frame.access_more = more;
}

static void follow_keyboard(void) {
    uint32_t keyboard = driver_keyboard();
    if (keyboard != driver_keyboard_keep) {
        android_ime_request(keyboard == driver_keyboard_show);
    }
}

static void follow_edit(void) {
    JuiEditState state;
    uint32_t field = jui_row_none;
    (void)driver_edit_state(&state, &field);
    struct input_edit edit = {android_thread_edits(), android_thread_typed(), field,         state.flags,      state.selection_start, state.selection_end,
                              state.compose_start,   state.compose_end, state.text.bytes, state.text.length};
    uint32_t length = input_edit_pack(&edit, frame.edit, sizeof frame.edit);
    if (length > 0) {
        android_ime_edit(frame.edit, length);
    }
}

static void follow_requests(void) {
    uint32_t requests = driver_requests();
    JuiBytes clip = driver_clip();
    if ((requests & jui_request_copy) != 0 && clip.length > 0) {
        android_ime_copy(clip.bytes, clip.length);
    }
    if ((requests & jui_request_paste) != 0) {
        android_ime_paste();
    }
    if ((requests & jui_request_route) != 0) {
        JuiRouteChange change = driver_route_take();
        android_route_changed(change.how, change.text.bytes, change.text.length);
    }
    if ((requests & jui_request_save) != 0) {
        JuiSaveChunk chunk = driver_save_take();
        android_save_chunk(&chunk);
    }
}

static void tell_catalogs(const DriverReport *report) {
    const uint8_t *name = (const uint8_t *)report->catalog;
    if (report->registered != frame.seen.registered) {
        android_note_text("catalog package registered", name, (uint32_t)strlen(report->catalog), report->registered);
    }
    if (report->unlinked != frame.seen.unlinked) {
        android_note_text("catalog not linked, refused with CATALOG_NOT_FOUND", name, (uint32_t)strlen(report->catalog), report->unlinked);
    }
}

static void tell_report(void) {
    DriverReport report = driver_report();
    tell_catalogs(&report);
    if (report.refused != frame.seen.refused) {
        android_note("record refused by the core, kind and status", report.refused_kind, report.refused_status);
    }
    if (report.sent != frame.seen.sent) {
        android_note("records handed to the agent, bytes", report.sent - frame.seen.sent, report.sent);
    }
    if (report.dropped != frame.seen.dropped) {
        android_note("instances refused by the list", report.dropped, frame.instances);
    }
    if (report.applied != frame.seen.applied) {
        android_note("core frame, records applied and instances", report.applied - frame.seen.applied, frame.instances);
    }
    frame.seen = report;
}

static const struct render_list *paint(void) {
    if (!frame.gpu) {
        return driver_paint(true);
    }
    const struct render_list *list = store_parts(driver_paint_whole(upload_tile));
    upload_tiles();
    return list;
}

const struct render_list *frame_build(bool *fresh) {
    take_records();
    bool wanted = give_fonts() || *fresh;
    driver_frame();
    *fresh = give_fallback();
    hand_on();
    const struct render_list *list = wanted || !driver_still() ? paint() : NULL;
    frame.instances = list != NULL ? list->total : frame.instances;
    tell_access();
    follow_edit();
    follow_keyboard();
    follow_requests();
    tell_report();
    return list;
}

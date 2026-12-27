#include "platform/linux/client/client.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "core/eval/eval.h"
#include "core/host/fonts.h"

struct client_font_file {
    const uint8_t *bytes;
    uint32_t size;
};

enum { client_outgoing_bytes = 16384, client_micros_per_second = 1000000, client_link_slots = 2 };

struct client_state {
    Transport transport;
    PackagesProtocol linked;
    struct client_font_file files[jui_font_file_count];
    uint32_t frames;
    uint32_t fonts;
    bool refusal_told;
    bool advanced;
    uint32_t links_first;
    uint32_t links_held;
    uint32_t link_lengths[client_link_slots];
    char links[client_link_slots][jui_route_open_bytes];
    _Alignas(records_align) uint8_t outgoing[client_outgoing_bytes];
};

static struct client_state client;

bool client_open(const ClientConfig *config) {
    memset(client.files, 0, sizeof client.files);
    client.frames = 0;
    client.fonts = 0;
    client.refusal_told = false;
    client.advanced = false;
    client.links_first = 0;
    client.links_held = 0;
    if (!packages_protocol(&packages_of_app, &client.linked) || !driver_start(&packages_of_app, config->theme)) {
        return false;
    }
    TransportConfig wire = {config->stream_url, config->action_url, client.linked.config, 0, 0, 0};
    bool opened = transport_open(&client.transport, &wire);
    if (opened && !transport_number_presses(&client.transport)) {
        fprintf(stderr, "jui: no random number, so the presses go without theirs\n");
    }
    return opened;
}

void client_close(void) {
    transport_close(&client.transport);
}

bool client_font(uint32_t file, const uint8_t *bytes, uint32_t size) {
    if (file >= jui_font_file_count || !jui_fonts_add(file, bytes, size)) {
        return false;
    }
    driver_font_noted(file, bytes, size);
    client.files[file] = (struct client_font_file){bytes, size};
    client.fonts++;
    return true;
}

bool client_atlas(uint8_t *texels) {
    bool reset = driver_atlas(texels, client_atlas_side);
    client.fonts = 0;
    for (uint32_t file = 0; file < jui_font_file_count; file++) {
        struct client_font_file kept = client.files[file];
        client.fonts += kept.bytes != NULL && jui_fonts_add(file, kept.bytes, kept.size) ? 1u : 0u;
    }
    return reset;
}

uint32_t client_descriptors(struct pollfd *descriptors, uint32_t capacity) {
    return transport_descriptors(&client.transport, descriptors, capacity);
}

static uint64_t earlier(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

uint64_t client_next_at(bool can_show) {
    return earlier(transport_wake_at(&client.transport), driver_next_at(can_show));
}

static void tell_refusal(void) {
    DriverReport report = driver_report();
    if (report.refused == 0 || client.refusal_told) {
        return;
    }
    client.refusal_told = true;
    fprintf(stderr, "jui: core refused a record (kind %u, status %u), the agent gets an error\n", report.refused_kind, report.refused_status);
}

bool client_step(uint64_t now, uint64_t wall) {
    uint64_t next = driver_next_at(true);
    driver_begin(now, wall);
    transport_step(&client.transport, now);
    uint32_t length = 0;
    const uint8_t *records = transport_records(&client.transport, &length);
    uint32_t used = driver_records(records, length);
    transport_records_drained(&client.transport, used);
    client.advanced = client.advanced && used == 0;
    tell_refusal();
    bool due = now >= next;
    if (due) {
        driver_frame();
    }
    return used > 0 || due;
}

static bool allowed_while_disconnected(const uint8_t *record) {
    uint32_t kind = 0;
    memcpy(&kind, record + offsetof(RecordsHeader, kind), sizeof kind);
    return kind == records_kind_viewport || kind == records_kind_preferences;
}

static bool input_blocked(void) {
    return client_disconnected() || transport_delete_held(&client.transport);
}

void client_input(const uint8_t *records, uint32_t length) {
    bool down = input_blocked();
    uint32_t offset = 0;
    client.advanced = false;
    for (uint32_t size = records_check(records, length); size > 0; size = records_check(records + offset, length - offset)) {
        if (!down || allowed_while_disconnected(records + offset)) {
            driver_input(records + offset, size);
        }
        offset += size;
    }
}

static uint32_t record_kind(const uint8_t *record) {
    uint32_t kind = 0;
    memcpy(&kind, record + offsetof(RecordsHeader, kind), sizeof kind);
    return kind;
}

static void keep_link(const uint8_t *record) {
    if (client.links_held == client_link_slots) {
        fprintf(stderr, "jui: a link was dropped, two already wait\n");
        return;
    }
    RecordsSpan url;
    memcpy(&url, record + offsetof(RecordsOpenUrl, url), sizeof url);
    if (url.length > jui_route_open_bytes) {
        return;
    }
    uint32_t slot = (client.links_first + client.links_held) % client_link_slots;
    memcpy(client.links[slot], record + url.offset, url.length);
    client.link_lengths[slot] = url.length;
    client.links_held++;
}

static uint32_t fitting(JuiBytes bytes) {
    uint32_t place = 0;
    uint32_t size = records_check(bytes.bytes, bytes.length);
    while (size > 0 && place + size <= client_outgoing_bytes && record_kind(bytes.bytes + place) != records_kind_open_url) {
        place += size;
        size = records_check(bytes.bytes + place, bytes.length - place);
    }
    return place;
}

static bool link_taken(JuiBytes bytes) {
    uint32_t size = records_check(bytes.bytes, bytes.length);
    if (size == 0 || record_kind(bytes.bytes) != records_kind_open_url) {
        return false;
    }
    keep_link(bytes.bytes);
    driver_sent(size);
    return true;
}

static void hand_on(void) {
    bool down = input_blocked();
    for (JuiBytes bytes = driver_outgoing(); bytes.length > 0; bytes = driver_outgoing()) {
        if (link_taken(bytes)) {
            continue;
        }
        uint32_t length = fitting(bytes);
        if (down) {
            driver_sent(length > 0 ? length : bytes.length);
            continue;
        }
        memcpy(client.outgoing, bytes.bytes, length);
        uint32_t taken = transport_send(&client.transport, client.outgoing, length);
        driver_sent(taken);
        if (taken < length || length == 0) {
            return;
        }
    }
}

JuiBytes client_link(void) {
    uint32_t first = client.links_first;
    return client.links_held == 0 ? (JuiBytes){NULL, 0} : (JuiBytes){(const uint8_t *)client.links[first], client.link_lengths[first]};
}

void client_link_taken(void) {
    client.links_first = (client.links_first + 1) % client_link_slots;
    client.links_held -= client.links_held > 0 ? 1u : 0u;
}

static void advance(uint64_t now, uint64_t wall) {
    driver_begin(now, wall);
    driver_frame();
    hand_on();
    client.frames++;
}

static void advance_once(uint64_t now, uint64_t wall) {
    if (!client.advanced) {
        advance(now, wall);
    }
    client.advanced = false;
}

bool client_still(uint64_t now, uint64_t wall) {
    advance(now, wall);
    client.advanced = !driver_still();
    return !client.advanced;
}

const struct render_list *client_frame(uint64_t now, uint64_t wall, bool settle) {
    advance_once(now, wall);
    return driver_paint(settle);
}

const struct render_list *client_frame_whole(uint64_t now, uint64_t wall, DriverUpload upload) {
    advance_once(now, wall);
    return driver_paint_whole(upload);
}

bool client_tile(struct text_atlas_upload *tile) {
    return driver_tile(tile);
}

bool client_tiles_done(void) {
    return driver_tiles_done();
}

const uint8_t *client_access(uint32_t *length) {
    return driver_access(length);
}

bool client_access_reaches(uint32_t identity) {
    return !input_blocked() && driver_access_reaches(identity);
}

bool client_access_pressed(uint32_t identity, int32_t across, int32_t down) {
    return !input_blocked() && driver_access_pressed(identity, across, down);
}

bool client_disconnected(void) {
    const TransportStatus *status = transport_status(&client.transport);
    bool retrying = status->state == transport_state_waiting || status->state == transport_state_connecting;
    return retrying && status->failures > 0;
}

static uint32_t ceil_seconds(uint64_t micros) {
    uint64_t seconds = (micros + client_micros_per_second - 1) / client_micros_per_second;
    return seconds > UINT32_MAX ? UINT32_MAX : (uint32_t)seconds;
}

uint32_t client_retry_seconds(uint64_t now) {
    const TransportStatus *status = transport_status(&client.transport);
    if (status->state != transport_state_waiting || status->retry_at <= now) {
        return 0;
    }
    return ceil_seconds(status->retry_at - now);
}

uint32_t client_retry_interval_seconds(void) {
    uint64_t delay = transport_retry_delay(&client.transport);
    return delay == 0 ? 0u : ceil_seconds(delay);
}

ClientReport client_report(void) {
    ClientReport report = {*transport_status(&client.transport), driver_report(), driver_digest(), client.frames, client.fonts};
    return report;
}

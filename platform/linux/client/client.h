#ifndef JUI_PLATFORM_LINUX_CLIENT_CLIENT_H
#define JUI_PLATFORM_LINUX_CLIENT_CLIENT_H

#include <poll.h>
#include <stdbool.h>
#include <stdint.h>

#include "core/bytes/bytes.h"

#include "platform/linux/transport/transport.h"
#include "platform/native/driver/driver.h"

enum client_limits { client_poll_count = transport_poll_count, client_atlas_side = 512 };

typedef struct {
    const char *stream_url;
    const char *action_url;
    DriverTheme theme;
} ClientConfig;

typedef struct {
    TransportStatus transport;
    DriverReport driver;
    uint64_t digest;
    uint32_t frames;
    uint32_t fonts;
} ClientReport;

bool client_open(const ClientConfig *config);
void client_close(void);
bool client_font(uint32_t file, const uint8_t *bytes, uint32_t size);
bool client_atlas(uint8_t *texels);
uint32_t client_descriptors(struct pollfd *descriptors, uint32_t capacity);
uint64_t client_next_at(bool can_show);
bool client_step(uint64_t now, uint64_t wall);
void client_input(const uint8_t *records, uint32_t length);
bool client_still(uint64_t now, uint64_t wall);
const struct render_list *client_frame(uint64_t now, uint64_t wall, bool settle);
const struct render_list *client_frame_whole(uint64_t now, uint64_t wall, DriverUpload upload);
bool client_tile(struct text_atlas_upload *tile);
bool client_tiles_done(void);
const uint8_t *client_access(uint32_t *length);
bool client_access_reaches(uint32_t identity);
bool client_access_pressed(uint32_t identity, int32_t across, int32_t down);
JuiBytes client_link(void);
void client_link_taken(void);
bool client_disconnected(void);
uint32_t client_retry_seconds(uint64_t now);
uint32_t client_retry_interval_seconds(void);
ClientReport client_report(void);

#endif

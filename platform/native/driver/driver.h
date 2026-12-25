#ifndef JUI_PLATFORM_NATIVE_DRIVER_DRIVER_H
#define JUI_PLATFORM_NATIVE_DRIVER_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/frame.h"
#include "core/replay/replay.h"
#include "platform/native/packages/packages.h"
#include "render/render.h"
#include "text/atlas/atlas.h"

enum driver_limits {
    driver_part_capacity = 256,
    driver_part_limit = 64,
    driver_frame_capacity = driver_part_capacity * driver_part_limit,
    driver_atlas_side = 256,
    driver_tiles_per_frame = 16,
    driver_name_bytes = 96
};

enum driver_keyboard { driver_keyboard_keep = 0, driver_keyboard_show = 1, driver_keyboard_hide = 2 };

enum driver_replay_fonts { driver_font_system_slot = jui_replay_font_cap - 1 };

typedef struct {
    uint32_t applied;
    uint32_t refused;
    uint32_t refused_kind;
    uint32_t refused_status;
    uint32_t registered;
    uint32_t unlinked;
    uint32_t missing;
    uint32_t dropped;
    uint32_t sent;
    uint32_t tiles;
    uint32_t nodes;
    char catalog[driver_name_bytes];
} DriverReport;

typedef struct {
    uint32_t theme;
    uint32_t mode;
    uint32_t density;
} DriverTheme;

typedef bool (*DriverUpload)(const struct text_atlas_upload *tile);

bool driver_start(const PackagesList *list, DriverTheme theme);
bool driver_atlas(uint8_t *texels, int32_t side);
struct text_atlas *driver_text_atlas(void);
struct render_list *driver_list(const struct render_surface *surface);
void driver_begin(uint64_t micros, uint64_t wall);
void driver_input(const uint8_t *bytes, uint32_t length);
uint32_t driver_records(const uint8_t *bytes, uint32_t length);
void driver_frame(void);
JuiBytes driver_outgoing(void);
void driver_sent(uint32_t used);
const struct render_list *driver_paint(bool settle);
const struct render_list *driver_paint_whole(DriverUpload upload);
uint32_t driver_parts(void);
const struct render_list *driver_part(uint32_t part);
bool driver_tile(struct text_atlas_upload *tile);
bool driver_tiles_done(void);
const uint8_t *driver_access(uint32_t *length);
bool driver_access_reaches(uint32_t identity);
bool driver_access_pressed(uint32_t identity, int32_t across, int32_t down);
bool driver_access_more(void);
uint32_t driver_keyboard(void);
DriverReport driver_report(void);
uint64_t driver_digest(void);
uint64_t driver_next_at(bool can_show);
bool driver_still(void);
uint32_t driver_cursor(void);
uint32_t driver_texts(void);
JuiBytes driver_text(uint32_t index);
bool driver_text_new(void);
uint32_t driver_requests(void);
JuiBytes driver_clip(void);
JuiSaveChunk driver_save_take(void);
JuiRouteChange driver_route_take(void);
bool driver_edit_state(JuiEditState *state, uint32_t *field);
void driver_font_noted(uint32_t file, const uint8_t *bytes, uint32_t size);
const JuiReplay *driver_replay(void);
void driver_bind(uint32_t mask);
void driver_snapshot_passed(const JuiReplayEntry *entry);
bool driver_snapshot(const JuiReplayEntry *entry);

#endif

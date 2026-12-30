#ifndef JUI_PLATFORM_LINUX_INPUT_INPUT_H
#define JUI_PLATFORM_LINUX_INPUT_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/wayland/wayland.h"
#include "records/records.h"

enum linux_input_limits { linux_input_bytes = 4608, linux_input_paste_bytes = 4352, linux_input_scale_unit = 120, linux_input_subpixels = 64, linux_input_left_button = 0x110, linux_input_right_button = 0x111 };

typedef struct {
    uint64_t time;
    uint32_t scale;
    int32_t top;
} LinuxInputPlace;

typedef struct {
    bool known;
    uint32_t last_ms;
    int64_t event;
    int64_t offset;
    uint64_t previous;
} LinuxInputClock;

typedef struct {
    LinuxInputClock clock;
    RecordsWriter writer;
    uint32_t sequence;
    uint32_t buttons;
    _Alignas(records_align) uint8_t bytes[linux_input_bytes];
} LinuxInput;

void linux_input_open(LinuxInput *input);
uint32_t linux_input_event(LinuxInput *input, const struct wayland_input *event, const LinuxInputPlace *place);
uint32_t linux_input_viewport(LinuxInput *input, const struct wayland_size *size, int32_t top, uint64_t time);
uint32_t linux_input_preferences(LinuxInput *input, uint32_t scheme, uint64_t time);
uint32_t linux_input_key_code(const struct wayland_input *event);
bool linux_input_moves_focus(const struct wayland_input *event);
uint32_t linux_input_paste(LinuxInput *input, const uint8_t *text, uint32_t length, uint64_t time, uint32_t *taken);
uint32_t linux_input_a11y_action(LinuxInput *input, uint32_t node, uint32_t action, uint64_t time);
const uint8_t *linux_input_records(const LinuxInput *input);

#endif

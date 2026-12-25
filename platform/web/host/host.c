#include "platform/web/host/host.h"

#include <string.h>

static uint32_t commands[host_command_capacity][host_command_words];
static uint32_t command_count;

uint32_t host_address(const void *pointer) {
    return (uint32_t)(uintptr_t)pointer;
}

bool host_push(uint32_t operation, uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) {
    if (command_count >= host_command_capacity) {
        return false;
    }
    uint32_t *row = commands[command_count++];
    row[0] = operation;
    row[1] = first;
    row[2] = second;
    row[3] = third;
    row[4] = fourth;
    return true;
}

const uint32_t *host_commands(void) {
    return &commands[0][0];
}

uint32_t host_command_count(void) {
    return command_count;
}

void host_commands_clear(void) {
    command_count = 0;
}

#define _GNU_SOURCE
#include "memory_probe.h"

#include <fcntl.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum {
    proc_text_capacity = 16384,
    link_text_capacity = 256,
    path_capacity = 64,
    descriptor_scan_limit = 1024,
    bytes_per_kib = 1024
};

static char proc_text[proc_text_capacity];
static char link_text[link_text_capacity];
static char path_text[path_capacity];

static uint64_t read_text(const char *path) {
    int descriptor = open(path, O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) return 0;
    uint64_t length = 0;
    for (;;) {
        ssize_t bytes_read = read(descriptor, proc_text + length, proc_text_capacity - 1 - length);
        if (bytes_read <= 0) break;
        length += (uint64_t)bytes_read;
    }
    close(descriptor);
    proc_text[length] = 0;
    return length;
}

static uint64_t parse_number(const char *text) {
    uint64_t value = 0;
    while (*text == ' ' || *text == '\t') text++;
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (uint64_t)(*text - '0');
        text++;
    }
    return value;
}


static const char *field_text(const char *key) {
    uint64_t key_length = strlen(key);
    const char *line = proc_text;
    while (*line) {
        if (strncmp(line, key, key_length) == 0) return line + key_length;
        const char *next = strchr(line, '\n');
        if (next == NULL) break;
        line = next + 1;
    }
    return NULL;
}

static uint64_t field_value(const char *key) {
    const char *text = field_text(key);
    return text != NULL ? parse_number(text) : 0;
}

static uint64_t sized_kib(const char *text) {
    uint64_t value = parse_number(text);
    while (*text == ' ' || *text == '\t' || (*text >= '0' && *text <= '9')) text++;
    if (strncmp(text, "KiB", 3) == 0) return value;
    if (strncmp(text, "MiB", 3) == 0) return value * bytes_per_kib;
    if (strncmp(text, "GiB", 3) == 0) return value * bytes_per_kib * bytes_per_kib;
    return value / bytes_per_kib;
}

static uint64_t drm_field(const char *modern_key, const char *legacy_key) {
    const char *modern = field_text(modern_key);
    if (modern != NULL) return sized_kib(modern);
    const char *legacy = field_text(legacy_key);
    return legacy != NULL ? sized_kib(legacy) : 0;
}

static int is_drm_descriptor(int descriptor) {
    snprintf(path_text, sizeof path_text, "/proc/self/fd/%d", descriptor);
    ssize_t length = readlink(path_text, link_text, sizeof link_text - 1);
    if (length <= 0) return 0;
    link_text[length] = 0;
    return strncmp(link_text, "/dev/dri/", strlen("/dev/dri/")) == 0;
}

static void add_drm_usage(ProcessMemory *memory) {
    for (int descriptor = 0; descriptor < descriptor_scan_limit; descriptor++) {
        if (!is_drm_descriptor(descriptor)) continue;
        memory->drm_node_count++;
        snprintf(path_text, sizeof path_text, "/proc/self/fdinfo/%d", descriptor);
        if (read_text(path_text) == 0) continue;
        memory->drm_vram_kib += drm_field("drm-total-vram:", "drm-memory-vram:");
        memory->drm_gtt_kib += drm_field("drm-total-gtt:", "drm-memory-gtt:");
    }
}

int memory_probe_has_mapping(const char *name) {
    int descriptor = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) return 0;
    uint64_t name_length = strlen(name);
    uint64_t carried = 0;
    int found = 0;
    for (;;) {
        ssize_t bytes_read = read(descriptor, proc_text + carried, proc_text_capacity - 1 - carried);
        if (bytes_read <= 0) break;
        uint64_t length = carried + (uint64_t)bytes_read;
        proc_text[length] = 0;
        if (strstr(proc_text, name) != NULL) found = 1;
        carried = length > name_length ? name_length : length;
        memmove(proc_text, proc_text + length - carried, carried);
    }
    close(descriptor);
    return found;
}

ProcessMemory memory_probe_process(void) {
    ProcessMemory memory = {0};
    if (read_text("/proc/self/status") > 0) {
        memory.rss_kib = field_value("VmRSS:");
        memory.rss_anonymous_kib = field_value("RssAnon:");
        memory.rss_file_kib = field_value("RssFile:");
        memory.rss_shared_memory_kib = field_value("RssShmem:");
    }
    if (read_text("/proc/self/smaps_rollup") > 0) {
        memory.private_dirty_kib = field_value("Private_Dirty:");
    }
    struct mallinfo2 heap = mallinfo2();
    memory.heap_in_use_kib = (uint64_t)(heap.uordblks + heap.hblkhd) / bytes_per_kib;
    add_drm_usage(&memory);
    return memory;
}

void memory_probe_print(const char *step, ProcessMemory memory, uint64_t gpu_budget_used_kib,
                        uint64_t library_gpu_bytes) {
    printf("step=%s rss_kib=%llu anon_kib=%llu file_kib=%llu shmem_kib=%llu private_dirty_kib=%llu heap_kib=%llu drm_nodes=%llu "
           "drm_vram_kib=%llu drm_gtt_kib=%llu budget_used_kib=%llu library_gpu_kib=%llu\n",
           step, (unsigned long long)memory.rss_kib, (unsigned long long)memory.rss_anonymous_kib,
           (unsigned long long)memory.rss_file_kib, (unsigned long long)memory.rss_shared_memory_kib,
           (unsigned long long)memory.private_dirty_kib,
           (unsigned long long)memory.heap_in_use_kib, (unsigned long long)memory.drm_node_count,
           (unsigned long long)memory.drm_vram_kib, (unsigned long long)memory.drm_gtt_kib,
           (unsigned long long)gpu_budget_used_kib, (unsigned long long)(library_gpu_bytes / bytes_per_kib));
    fflush(stdout);
}

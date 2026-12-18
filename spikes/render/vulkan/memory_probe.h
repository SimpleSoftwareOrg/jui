#ifndef JUI_MEMORY_PROBE_H
#define JUI_MEMORY_PROBE_H

#include <stdint.h>

typedef struct {
    uint64_t rss_kib;
    uint64_t rss_anonymous_kib;
    uint64_t rss_file_kib;
    uint64_t rss_shared_memory_kib;
    uint64_t private_dirty_kib;
    uint64_t heap_in_use_kib;
    uint64_t drm_node_count;
    uint64_t drm_vram_kib;
    uint64_t drm_gtt_kib;
} ProcessMemory;

ProcessMemory memory_probe_process(void);
int memory_probe_has_mapping(const char *name);
void memory_probe_print(const char *step, ProcessMemory memory, uint64_t gpu_budget_used_kib,
                        uint64_t library_gpu_bytes);

#endif

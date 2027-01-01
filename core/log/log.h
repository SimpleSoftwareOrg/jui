#ifndef JUI_CORE_LOG_LOG_H
#define JUI_CORE_LOG_LOG_H

#include <stdint.h>

#include "core/bytes/bytes.h"
#include "records/records.h"

#ifndef JUI_LOG_CAP
#define JUI_LOG_CAP 1
#endif
#ifndef JUI_LOG_TEXT_BYTES
#define JUI_LOG_TEXT_BYTES 8192
#endif
#ifndef JUI_LOG_LINE_CAP
#define JUI_LOG_LINE_CAP 256
#endif
#ifndef JUI_LOG_LINE_BYTES
#define JUI_LOG_LINE_BYTES 256
#endif

enum {
    jui_log_cap = JUI_LOG_CAP,
    jui_log_text_bytes = JUI_LOG_TEXT_BYTES,
    jui_log_line_cap = JUI_LOG_LINE_CAP,
    jui_log_line_bytes = JUI_LOG_LINE_BYTES
};

typedef struct {
    uint32_t start;
    uint32_t length;
} JuiLogLine;

typedef struct {
    uint32_t surface;
    uint32_t component;
    uint32_t first;
    uint32_t count;
    uint32_t dropped;
    uint32_t head;
    uint32_t appended;
    uint32_t evicted;
    JuiLogLine lines[jui_log_line_cap];
    uint8_t text[jui_log_text_bytes];
} JuiLog;

typedef struct {
    JuiLog logs[jui_log_cap];
} JuiLogs;

typedef enum {
    jui_log_ok,
    jui_log_malformed,
    jui_log_full
} JuiLogStatus;

typedef struct {
    uint32_t kept;
    uint32_t appended;
    uint32_t evicted;
    uint32_t used_bytes;
} JuiLogCounts;

void jui_log_init(JuiLogs *logs);
__attribute__((warn_unused_result)) JuiLogStatus jui_log_append(JuiLogs *logs, const RecordsLogAppend *record);
void jui_log_forget(JuiLogs *logs, uint32_t surface);
__attribute__((warn_unused_result)) const JuiLog *jui_log_find(const JuiLogs *logs, uint32_t surface, uint32_t component);
__attribute__((warn_unused_result)) JuiBytes jui_log_line(const JuiLog *ring, uint32_t index);
__attribute__((warn_unused_result)) JuiLogCounts jui_log_counts(const JuiLog *ring);

#endif

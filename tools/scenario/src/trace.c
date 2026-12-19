#include "runner.h"

static const char *trace_directory;
static FILE *trace_file;

void runner_trace_open(const char *directory) {
    trace_directory = directory;
}

static FILE *trace_stream(void) {
    static char path[path_capacity];
    if (trace_file != 0 || trace_directory == 0) {
        return trace_file;
    }
    int written = snprintf(path, sizeof path, "%s/scroll.txt", trace_directory);
    trace_file = written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
    trace_directory = trace_file != 0 ? trace_directory : 0;
    return trace_file;
}

static uint32_t first_offset(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    return frame->scroll_count > 0 ? jui_component_state(&engine->tables, frame->row[frame->scrolls[0].node]) : 0;
}

void runner_trace_scroll(const JuiEngine *engine, uint32_t kind) {
    FILE *stream = trace_stream();
    const JuiDrag *drag = &engine->drag;
    if (stream == 0) {
        return;
    }
    fprintf(stream, "%u %u %d %u %u %u %u %u %u\n", kind, first_offset(engine), drag->over, drag->velocity,
        drag->speed, drag->forward ? 1U : 0U, drag->dragging ? 1U : 0U, drag->gliding ? 1U : 0U, drag->springing ? 1U : 0U);
}

bool runner_trace_close(void) {
    bool closed = trace_file == 0 || fclose(trace_file) == 0;
    trace_file = 0;
    return closed;
}

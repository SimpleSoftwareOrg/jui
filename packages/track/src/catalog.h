#ifndef JUI_PACKAGES_TRACK_SRC_CATALOG_H
#define JUI_PACKAGES_TRACK_SRC_CATALOG_H

#define track_catalog_hash 0x3279d14eu

enum {
    track_spans = 0,
    track_step_map = 1,
    track_kind_count = 2
};

enum {
    track_spans_rows = 0,
    track_spans_bars = 1,
    track_spans_from = 2,
    track_spans_to = 3,
    track_spans_unit = 4,
    track_spans_now = 5,
    track_spans_selection = 6,
    track_spans_label = 8,
    track_spans_action = 9,
    track_step_map_steps = 0,
    track_step_map_rows = 1,
    track_step_map_marks = 2,
    track_step_map_links = 3,
    track_step_map_selection = 4,
    track_step_map_label = 5,
    track_step_map_action = 6,
    track_step_map_toggle_action = 8,
};

enum {
    track_spans_unit_microseconds = 1,
    track_spans_unit_milliseconds = 2,
    track_spans_unit_minutes = 3,
    track_spans_unit_time_of_day = 4,
};

#endif

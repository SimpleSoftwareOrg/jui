#ifndef JUI_PACKAGES_LOG_SRC_CATALOG_H
#define JUI_PACKAGES_LOG_SRC_CATALOG_H

#define log_catalog_hash 0x2b716001u

enum {
    log_log_view = 0,
    log_kind_count = 1
};

enum {
    log_log_view_label = 0,
    log_log_view_follow_tail = 1,
    log_log_view_max_lines = 2,
    log_log_view_font = 3,
    log_log_view_diff = 4,
};

enum {
    log_log_view_font_code = 1,
    log_log_view_font_body = 2,
};

#endif

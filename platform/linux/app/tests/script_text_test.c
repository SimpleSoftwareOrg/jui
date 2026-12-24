#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/app/src/script_text.h"

enum { path_bytes = 64 };

static char path[path_bytes];

static bool written(const char *bytes) {
    (void)snprintf(path, sizeof path, "script_text_%d.script", (int)getpid());
    FILE *file = fopen(path, "wb");
    bool whole = file != NULL && fwrite(bytes, 1, strlen(bytes), file) == strlen(bytes);
    return file != NULL && fclose(file) == 0 && whole;
}

static bool next_is(struct script_text *text, const char *words) {
    struct script_line line = {NULL, 0};
    return script_text_next(text, &line) && line.length == strlen(words) && memcmp(line.start, words, line.length) == 0;
}

static void a_missing_file_and_a_folder_are_refused(ctest_t *test) {
    struct script_text text;
    CHECK(test, !script_text_open(&text, "no such file.script"));
    CHECK(test, !script_text_open(&text, "."));
}

static void an_empty_file_is_a_script_without_lines(ctest_t *test) {
    struct script_text text;
    struct script_line line;
    CHECK(test, written(""));
    CHECK(test, script_text_open(&text, path));
    CHECK(test, !script_text_next(&text, &line));
    CHECK_EQ_I64(test, remove(path), 0);
}

static void the_last_line_needs_no_newline(ctest_t *test) {
    struct script_text text;
    struct script_line line;
    CHECK(test, written("wait 2\n\nkey Tab"));
    CHECK(test, script_text_open(&text, path));
    CHECK_EQ_I64(test, remove(path), 0);
    CHECK(test, next_is(&text, "wait 2"));
    CHECK(test, next_is(&text, ""));
    CHECK(test, next_is(&text, "key Tab"));
    CHECK_EQ_U64(test, text.line, 3);
    CHECK(test, !script_text_next(&text, &line));
}

static void a_last_newline_adds_no_line(ctest_t *test) {
    struct script_text text;
    struct script_line line;
    CHECK(test, written("quit\n"));
    CHECK(test, script_text_open(&text, path));
    CHECK_EQ_I64(test, remove(path), 0);
    CHECK(test, next_is(&text, "quit"));
    CHECK(test, !script_text_next(&text, &line));
}

CTEST_SUITE("linux_script_text",
            {"a_missing_file_and_a_folder_are_refused", a_missing_file_and_a_folder_are_refused},
            {"an_empty_file_is_a_script_without_lines", an_empty_file_is_a_script_without_lines},
            {"the_last_line_needs_no_newline", the_last_line_needs_no_newline},
            {"a_last_newline_adds_no_line", a_last_newline_adds_no_line})

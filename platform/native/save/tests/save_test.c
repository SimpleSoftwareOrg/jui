#define _GNU_SOURCE 1

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/native/save/save.h"

enum { fifo_mode = 0600, fifo_alarm_usec = 20000, fill_bytes = 4096 };

static volatile sig_atomic_t alarm_count;
static int fifo_descriptor = -1;
static uint8_t drain_buffer[fill_bytes];

static JuiBytes bytes_of(const char *text) {
    JuiBytes bytes = {(const uint8_t *)text, (uint32_t)strlen(text)};
    return bytes;
}

static void the_folder_is_the_download_folder_or_home_downloads(ctest_t *test) {
    static char folder[native_save_path_bytes];
    CHECK(test, native_save_folder(NULL, "/home/someone", folder, sizeof folder));
    CHECK_EQ_STR(test, folder, "/home/someone/Downloads");
    CHECK(test, native_save_folder("/data/inbox", "/home/someone", folder, sizeof folder));
    CHECK_EQ_STR(test, folder, "/data/inbox");
    CHECK(test, native_save_folder("relative", "/home/someone", folder, sizeof folder));
    CHECK_EQ_STR(test, folder, "/home/someone/Downloads");
    CHECK(test, !native_save_folder(NULL, NULL, folder, sizeof folder));
}

static void a_name_cannot_leave_the_folder(ctest_t *test) {
    static char path[native_save_path_bytes];
    CHECK(test, native_save_path("/d", bytes_of("../x/y.csv"), path, sizeof path));
    CHECK_EQ_STR(test, path, "/d/_._x_y.csv");
    CHECK(test, native_save_path("/d", bytes_of(""), path, sizeof path));
    CHECK_EQ_STR(test, path, "/d/jui-save");
    CHECK(test, !native_save_path("/d", bytes_of("long name"), path, 8));
}

static void chunks_become_one_file(ctest_t *test) {
    static struct native_save save;
    char text[16] = {0};
    JuiSaveChunk first = {jui_save_begun, 0, bytes_of("rows.csv"), bytes_of("a,b\n")};
    JuiSaveChunk last = {jui_save_ended, 0, bytes_of(""), bytes_of("1,2\n")};
    CHECK(test, native_save_chunk(&save, ".", &first));
    CHECK(test, native_save_chunk(&save, ".", &last));
    CHECK_EQ_U64(test, save.saved, 1);
    CHECK_EQ_U64(test, save.written, 8);
    FILE *file = fopen("./rows.csv", "rb");
    CHECK(test, file != NULL);
    size_t read = file != NULL ? fread(text, 1, sizeof text - 1, file) : 0;
    CHECK(test, file == NULL || fclose(file) == 0);
    CHECK_EQ_U64(test, read, 8);
    CHECK_EQ_STR(test, text, "a,b\n1,2\n");
    CHECK(test, remove("./rows.csv") == 0);
}

static void drain_on_alarm(int signal_number) {
    int saved_errno = errno;
    (void)signal_number;
    alarm_count++;
    while (fifo_descriptor >= 0 && read(fifo_descriptor, drain_buffer, sizeof drain_buffer) > 0) {
    }
    errno = saved_errno;
}

static void fill_fifo(int descriptor) {
    static const uint8_t fill[fill_bytes];
    uint8_t byte = 0;
    while (write(descriptor, fill, sizeof fill) > 0) {
    }
    while (write(descriptor, &byte, 1) > 0) {
    }
}

static bool arm_alarm(struct sigaction *previous) {
    struct sigaction action;
    struct itimerval timer;
    memset(&action, 0, sizeof action);
    memset(&timer, 0, sizeof timer);
    action.sa_handler = drain_on_alarm;
    timer.it_value.tv_usec = fifo_alarm_usec;
    return sigaction(SIGALRM, &action, previous) == 0 && setitimer(ITIMER_REAL, &timer, NULL) == 0;
}

static bool disarm_alarm(const struct sigaction *previous) {
    struct itimerval timer;
    memset(&timer, 0, sizeof timer);
    bool stopped = setitimer(ITIMER_REAL, &timer, NULL) == 0;
    bool restored = sigaction(SIGALRM, previous, NULL) == 0;
    return stopped && restored;
}

static bool open_fifo_save(struct native_save *save, const char *name, const char *path) {
    JuiSaveChunk first = {jui_save_begun, 0, bytes_of(name), bytes_of("")};
    (void)unlink(path);
    alarm_count = 0;
    if (mkfifo(path, fifo_mode) != 0) {
        return false;
    }
    fifo_descriptor = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fifo_descriptor < 0 || !native_save_chunk(save, ".", &first)) {
        return false;
    }
    fill_fifo(fifo_descriptor);
    return true;
}

static void close_fifo_save(ctest_t *test, const char *path, const char *expected) {
    char text[8] = {0};
    size_t wanted = strlen(expected);
    ssize_t got = fifo_descriptor >= 0 ? read(fifo_descriptor, text, sizeof text - 1) : -1;
    CHECK_EQ_U64(test, (uint64_t)(got > 0 ? got : 0), wanted);
    CHECK_EQ_STR(test, text, expected);
    CHECK(test, fifo_descriptor >= 0 && close(fifo_descriptor) == 0);
    fifo_descriptor = -1;
    CHECK(test, remove(path) == 0);
}

static void a_write_interrupted_by_a_signal_completes(ctest_t *test) {
    static struct native_save save;
    struct sigaction previous;
    const char *path = "./interrupted.fifo";
    const char *payload = "ok";
    JuiSaveChunk last = {jui_save_ended, 0, bytes_of(""), bytes_of(payload)};
    bool ready = open_fifo_save(&save, "interrupted.fifo", path);
    CHECK(test, ready);
    bool armed = ready && arm_alarm(&previous);
    CHECK(test, armed);
    bool wrote = armed && native_save_chunk(&save, ".", &last);
    CHECK(test, armed && disarm_alarm(&previous));
    CHECK(test, wrote);
    CHECK_EQ_U64(test, (uint64_t)alarm_count, 1);
    CHECK_EQ_U64(test, save.saved, 1);
    CHECK_EQ_U64(test, save.written, strlen(payload));
    close_fifo_save(test, path, payload);
}

CTEST_SUITE("save", {"the_folder_is_the_download_folder_or_home_downloads", the_folder_is_the_download_folder_or_home_downloads},
            {"a_name_cannot_leave_the_folder", a_name_cannot_leave_the_folder}, {"chunks_become_one_file", chunks_become_one_file},
            {"a_write_interrupted_by_a_signal_completes", a_write_interrupted_by_a_signal_completes})

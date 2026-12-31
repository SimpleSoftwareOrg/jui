#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum {
    EXIT_FAILED = 1, EXIT_GONE = 75, EXIT_NO_EXEC = 126, EXIT_NOT_FOUND = 127,
    EXIT_SIGNAL_BASE = 128, MIN_ARGC = 5, FD_FIRST_EXTRA = 3,
    POLL_CAP_MS = 60000,
    MAX_SECONDS = 86400000, MAX_FD = 1048576, MAX_PID = 2147483647,
    STAT_CAP = 511, PATH_CAP = 4096, LINE_CAP = 64
};

struct keep_state {
    int64_t seconds;
    int alive_fd, wake_read, wake_write;
    pid_t child_pid;
    uint64_t start_ms;
    const char *result_path;
    struct sigaction old_term, old_hup;
};

static struct keep_state keep_ctx;
static char stat_buf[STAT_CAP + 1];
static char proc_path[LINE_CAP];
static char temp_path[PATH_CAP];
static char out_line[LINE_CAP];

static void wake_handler(int signal_num) {
    char byte_val = (char)(signal_num & 1);
    int saved_err = errno;
    ssize_t wrote = write(keep_ctx.wake_write, &byte_val, 1);
    (void)wrote;
    errno = saved_err;
}

static bool parse_digits(const char *text, int64_t limit, int64_t *value_out) {
    int64_t value = 0;
    if (text[0] == '\0') return false;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] < '0' || text[index] > '9') return false;
        int64_t digit = (int64_t)(text[index] - '0');
        if (value > (limit - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *value_out = value;
    return true;
}

static bool monotonic_ms(uint64_t *out_ms) {
    struct timespec stamp;
    if (clock_gettime(CLOCK_MONOTONIC, &stamp) != 0) return false;
    if (stamp.tv_sec < 0 || stamp.tv_nsec < 0 || stamp.tv_nsec >= 1000000000L) return false;
    *out_ms = (uint64_t)stamp.tv_sec * 1000ULL + (uint64_t)stamp.tv_nsec / 1000000ULL;
    return true;
}

static bool end_process(pid_t target, int sig_num) {
    if (target <= 1) return false;
    return kill(target, sig_num) == 0 || errno == ESRCH;
}

static bool parse_parent(char *text, pid_t *parent_out, char *state_out) {
    char *mark = strrchr(text, ')');
    if (mark == NULL || mark[1] != ' ' || mark[2] == '\0' || mark[3] != ' ') return false;
    *state_out = mark[2];
    char *cursor = mark + 4;
    char *end = strchr(cursor, ' ');
    if (end != NULL) *end = '\0';
    int64_t value = 0;
    if (!parse_digits(cursor, MAX_PID, &value)) return false;
    *parent_out = (pid_t)value;
    return true;
}

static bool check_stat_entry(const char *name, pid_t owner, int sig_num, bool *found_out) {
    int64_t pid_val = 0;
    pid_t parent = 0;
    char state = '\0';
    if (!parse_digits(name, MAX_PID, &pid_val)) return true;
    int printed = snprintf(proc_path, sizeof(proc_path), "/proc/%s/stat", name);
    if (printed <= 0 || (size_t)printed >= sizeof(proc_path)) return false;
    int handle = open(proc_path, O_RDONLY);
    if (handle < 0) return true;
    ssize_t got = read(handle, stat_buf, STAT_CAP);
    (void)close(handle);
    if (got <= 0) return true;
    stat_buf[got] = '\0';
    if (!parse_parent(stat_buf, &parent, &state) || parent != owner) return true;
    if (state == 'Z') return true;
    *found_out = true;
    return end_process((pid_t)pid_val, sig_num);
}

static bool scan_children(pid_t owner, int sig_num, bool *found_out) {
    DIR *folder = opendir("/proc");
    if (folder == NULL) return false;
    bool all_good = true;
    for (struct dirent *entry = readdir(folder); entry != NULL && all_good; entry = readdir(folder)) {
        all_good = check_stat_entry(entry->d_name, owner, sig_num, found_out);
    }
    (void)closedir(folder);
    return all_good;
}

static bool reap_all(bool *empty_out) {
    int status = 0;
    pid_t got = waitpid(-1, &status, WNOHANG);
    while (got > 0) got = waitpid(-1, &status, WNOHANG);
    if (got < 0 && errno != ECHILD && errno != EINTR) return false;
    *empty_out = (got < 0 && errno == ECHILD);
    return true;
}

static bool wait_one(bool *empty_out) {
    int status = 0;
    pid_t got = waitpid(-1, &status, 0);
    while (got < 0 && errno == EINTR) got = waitpid(-1, &status, 0);
    if (got < 0 && errno != ECHILD) return false;
    *empty_out = (got < 0 && errno == ECHILD);
    return true;
}

static bool end_all(void) {
    pid_t owner = getpid();
    for (;;) {
        bool empty = false;
        if (!reap_all(&empty)) return false;
        if (empty) return true;
        bool stopped = false;
        bool killed = false;
        if (!scan_children(owner, SIGSTOP, &stopped)) return false;
        if (!scan_children(owner, SIGKILL, &killed)) return false;
        if (killed && !wait_one(&empty)) return false;
        if (empty) return true;
    }
}

static bool set_fd_flags(int handle, int extra_flags) {
    int flags = fcntl(handle, F_GETFL);
    if (flags < 0 || fcntl(handle, F_SETFL, flags | extra_flags) != 0) return false;
    int fd_flags = fcntl(handle, F_GETFD);
    return fd_flags >= 0 && fcntl(handle, F_SETFD, fd_flags | FD_CLOEXEC) == 0;
}

static bool prepare_signals(void) {
    struct sigaction ignore_act;
    struct sigaction child_act;
    memset(&ignore_act, 0, sizeof(ignore_act));
    memset(&child_act, 0, sizeof(child_act));
    ignore_act.sa_handler = SIG_IGN;
    if (sigaction(SIGTERM, &ignore_act, &keep_ctx.old_term) != 0) return false;
    if (sigaction(SIGHUP, &ignore_act, &keep_ctx.old_hup) != 0) return false;
    child_act.sa_handler = wake_handler;
    child_act.sa_flags = SA_NOCLDSTOP | SA_RESTART;
    return sigaction(SIGCHLD, &child_act, NULL) == 0;
}

static bool prepare_parent(void) {
    int pipe_fds[2];
    if (setsid() < 0 && errno != EPERM) return false;
    if (prctl(PR_SET_CHILD_SUBREAPER, 1UL, 0UL, 0UL, 0UL) != 0) return false;
    if (pipe(pipe_fds) != 0) return false;
    keep_ctx.wake_read = pipe_fds[0];
    keep_ctx.wake_write = pipe_fds[1];
    if (!set_fd_flags(keep_ctx.wake_read, O_NONBLOCK)) return false;
    if (!set_fd_flags(keep_ctx.wake_write, O_NONBLOCK)) return false;
    return prepare_signals();
}

static void close_extra_fds(void) {
    DIR *folder = opendir("/proc/self/fd");
    if (folder == NULL) _exit(EXIT_FAILED);
    int list_fd = dirfd(folder);
    for (struct dirent *entry = readdir(folder); entry != NULL; entry = readdir(folder)) {
        int64_t fd_val = 0;
        if (!parse_digits(entry->d_name, MAX_FD, &fd_val)) continue;
        if (fd_val >= FD_FIRST_EXTRA && (int)fd_val != list_fd) (void)close((int)fd_val);
    }
    (void)closedir(folder);
}

static void run_child(pid_t parent_pid, char *const command[]) {
    struct sigaction def_act;
    memset(&def_act, 0, sizeof(def_act));
    def_act.sa_handler = SIG_DFL;
    if (setsid() < 0) _exit(EXIT_FAILED);
    if (prctl(PR_SET_PDEATHSIG, (unsigned long)SIGKILL, 0UL, 0UL, 0UL) != 0) _exit(EXIT_FAILED);
    if (getppid() != parent_pid) _exit(EXIT_SIGNAL_BASE + SIGKILL);
    if (sigaction(SIGTERM, &keep_ctx.old_term, NULL) != 0) _exit(EXIT_FAILED);
    if (sigaction(SIGHUP, &keep_ctx.old_hup, NULL) != 0) _exit(EXIT_FAILED);
    if (sigaction(SIGCHLD, &def_act, NULL) != 0) _exit(EXIT_FAILED);
    close_extra_fds();
    execvp(command[0], command);
    _exit(errno == ENOENT ? EXIT_NOT_FOUND : EXIT_NO_EXEC);
}

static int check_alive(int alive_fd) {
    struct pollfd item = {alive_fd, POLLIN, 0};
    int ready = poll(&item, 1, 0);
    if (ready < 0) return errno == EINTR ? 0 : EXIT_FAILED;
    if (ready == 0) return 0;
    return (item.revents & POLLNVAL) != 0 ? EXIT_FAILED : EXIT_GONE;
}

static void drain_wake(int read_fd) {
    char scratch[64];
    while (read(read_fd, scratch, sizeof(scratch)) > 0) {
    }
}

static int status_to_code(int status) {
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return EXIT_SIGNAL_BASE + WTERMSIG(status);
    return EXIT_FAILED;
}

static int wait_poll(uint64_t deadline) {
    uint64_t now_ms = 0;
    if (!monotonic_ms(&now_ms)) return EXIT_FAILED;
    if (now_ms >= deadline) return -2;
    uint64_t step = deadline - now_ms;
    if (step > (uint64_t)POLL_CAP_MS) step = (uint64_t)POLL_CAP_MS;
    struct pollfd items[2] = {{keep_ctx.alive_fd, POLLIN, 0}, {keep_ctx.wake_read, POLLIN, 0}};
    int ready = poll(items, 2, (int)step);
    if (ready <= 0) return (ready < 0 && errno != EINTR) ? EXIT_FAILED : -1;
    if ((items[0].revents & POLLNVAL) != 0) return EXIT_FAILED;
    return (items[0].revents & (POLLIN | POLLHUP | POLLERR)) != 0 ? EXIT_GONE : -1;
}

static int wait_child(bool *late_out, int *code_out) {
    uint64_t deadline = keep_ctx.start_ms + (uint64_t)keep_ctx.seconds * 1000ULL;
    for (;;) {
        drain_wake(keep_ctx.wake_read);
        int status = 0;
        pid_t got = waitpid(-1, &status, WNOHANG);
        while (got > 0) {
            if (got == keep_ctx.child_pid) { *code_out = status_to_code(status); return 0; }
            got = waitpid(-1, &status, WNOHANG);
        }
        if (got < 0 && errno != EINTR && errno != ECHILD) return EXIT_FAILED;
        int step = wait_poll(deadline);
        if (step == -2) { *late_out = true; return 0; }
        if (step != -1) return step;
    }
}

static bool write_all(int handle, const char *data, size_t total) {
    size_t sent = 0;
    while (sent < total) {
        ssize_t got = write(handle, data + sent, total - sent);
        if (got < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        sent += (size_t)got;
    }
    return true;
}

static bool write_result(bool is_late, int code, int64_t took) {
    int path_len = snprintf(temp_path, sizeof(temp_path), "%s.new", keep_ctx.result_path);
    if (path_len <= 0 || (size_t)path_len >= sizeof(temp_path)) return false;
    int line_len = is_late ? snprintf(out_line, sizeof(out_line), "late %lld\n", (long long)took)
                           : snprintf(out_line, sizeof(out_line), "%d %lld\n", code, (long long)took);
    if (line_len <= 0 || (size_t)line_len >= sizeof(out_line)) return false;
    int handle = open(temp_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (handle < 0) return false;
    bool written = write_all(handle, out_line, (size_t)line_len);
    if (close(handle) != 0) written = false;
    if (!written || rename(temp_path, keep_ctx.result_path) != 0) {
        (void)unlink(temp_path);
        return false;
    }
    return true;
}

static bool parse_args(int count, char *words[]) {
    int64_t alive_val = 0;
    if (count < MIN_ARGC || words[3][0] == '\0') return false;
    if (!parse_digits(words[1], MAX_SECONDS, &keep_ctx.seconds)) return false;
    if (!parse_digits(words[2], MAX_FD, &alive_val)) return false;
    if (fcntl((int)alive_val, F_GETFD) < 0) return false;
    keep_ctx.alive_fd = (int)alive_val;
    keep_ctx.result_path = words[3];
    return true;
}

static int finish_run(int waited, bool is_late, int code) {
    uint64_t end_ms = 0;
    if (!monotonic_ms(&end_ms)) { (void)end_all(); return EXIT_FAILED; }
    int64_t took = (int64_t)((end_ms - keep_ctx.start_ms) / 1000ULL);
    if (!end_all()) {
        fprintf(stderr, "keep: a program did not end\n");
        return EXIT_FAILED;
    }
    if (waited != 0) return waited;
    return write_result(is_late, code, took) ? 0 : EXIT_FAILED;
}

int main(int count, char *words[]) {
    if (!parse_args(count, words) || !prepare_parent()) {
        fprintf(stderr, "keep: invalid arguments or setup failed\n");
        return EXIT_FAILED;
    }
    int alive_state = check_alive(keep_ctx.alive_fd);
    if (alive_state != 0) return alive_state;
    if (!monotonic_ms(&keep_ctx.start_ms)) return EXIT_FAILED;
    pid_t parent_pid = getpid();
    keep_ctx.child_pid = fork();
    if (keep_ctx.child_pid < 0) return EXIT_FAILED;
    if (keep_ctx.child_pid == 0) run_child(parent_pid, &words[4]);
    bool is_late = false;
    int code = EXIT_FAILED;
    int waited = wait_child(&is_late, &code);
    return finish_run(waited, is_late, code);
}

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum {
    MAX_FILES = 32768, HASH_CAP = 65536, HASH_MASK = 65535, ARENA_CAP = 2097152,
    TEXT_CAP = 1048576, PATH_CAP = 1024, ROWS_MAX = 256, FAULT_CAP = 4096,
    FAULT_TEXT_CAP = 524288, DEPTH_CAP = 32, TOKEN_CAP = 512,
    KIND_OPEN = 1, KIND_SHUT = 2, KIND_MAX = 4, KIND_MIN = 8, KIND_JUDGE = 16, KIND_SEALED = 32,
    FLAG_FILE = 1, FLAG_PROG = 2, FLAG_JUDGED = 4, FLAG_CALLED = 8,
    FLAG_NAMED = 16, FLAG_LOADED = 32, FLAG_QUEUED = 64
};

struct guard_row { const char *place; uint32_t kind_bit; };
struct file_info {
    uint32_t name_off, name_len, base_off, row_kinds;
    uint16_t slashes, flags;
    int32_t caller, loader, next_exact, next_base, next_depth;
};

static char root_dir[PATH_CAP], names_arena[ARENA_CAP], rows_arena[65536], fault_arena[FAULT_TEXT_CAP];
static char raw_text[TEXT_CAP + 1], clean_text[TEXT_CAP + 1], work_buf[TEXT_CAP + 1];
static char path_a[PATH_CAP], path_b[PATH_CAP], path_c[PATH_CAP], folder_buf[PATH_CAP];
static char norm_buf[PATH_CAP], word_buf[TOKEN_CAP], cur_dir_buf[PATH_CAP], tok_buf[TOKEN_CAP];
static char prefix_buf[PATH_CAP], kind_buf[32];
static struct file_info files_tab[MAX_FILES];
static struct guard_row guard_rows[ROWS_MAX];
static int32_t exact_head[HASH_CAP], base_head[HASH_CAP], depth_head[DEPTH_CAP];
static uint32_t sorted_idx[MAX_FILES], queue_buf[MAX_FILES], lqueue_buf[MAX_FILES];
static uint32_t hit_buf[MAX_FILES], cur_hits[MAX_FILES], fault_offs[FAULT_CAP];
static uint8_t hit_mark[MAX_FILES], cur_mark[MAX_FILES];
static size_t names_used, rows_used, fault_used;
static uint32_t file_count, row_count, fault_count, hit_count, cur_hit_count;
static bool word_matched;
static const char *norm_parts[64];
static size_t norm_lens[64];

static const char *const product_dirs[] = {
    "core/", "packages/", "catalogs/", "records/", "render/", "text/",
    "icons/", "protocol/", "platform/", "theme/", "demo/", "site/", NULL
};
static const char *const judged_pats[] = {
    "*.md", "LICENSE", ".gitignore", "prototypes/", "spikes/", "scenarios/",
    "tools/fonts/chunks/", "tools/fonts/marks.tsv", "catalogs/sdk_short.tsv",
    "tools/catalog/basic_extensions.json", "tools/catalog/basic_functions.json",
    "tools/tokens/*.awk", "tools/tokens/*.sh", "tools/tokens/flatten.jq",
    "platform/linux/vulkan/tools/", "platform/linux/wayland/tools/",
    "site/build.sh", "tools/agent_index/", NULL
};
static const char *const read_pats[] = {
    "*_test.*", "*_fuzz.c", "tools/scenario/tests/*.jsonl",
    "tools/scenario/tests/*.bin", "tools/scenario/explore/",
    "platform/web/tests/", "platform/android/tests/", NULL
};

static uint32_t fnv_hash(const char *text, size_t length) {
    uint32_t hash = 2166136261U;
    for (size_t index = 0; index < length; index++) {
        hash = (hash ^ (uint8_t)text[index]) * 16777619U;
    }
    return hash;
}

static bool starts_with(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

static bool ends_with(const char *text, const char *suffix) {
    size_t tlen = strlen(text), slen = strlen(suffix);
    return tlen >= slen && strcmp(text + tlen - slen, suffix) == 0;
}

static const char *base_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

static void dir_of(const char *path, char *out, size_t cap) {
    const char *slash = strrchr(path, '/');
    size_t len = slash != NULL ? (size_t)(slash - path) : 0;
    if (len >= cap) len = cap - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

static bool join_two(const char *left, const char *right, char *out, size_t cap) {
    size_t llen = strlen(left), rlen = strlen(right);
    if (llen + rlen + 2 > cap) return false;
    memcpy(out, left, llen);
    out[llen] = '/';
    memcpy(out + llen + 1, right, rlen + 1);
    return true;
}

static bool join_slash(const char *left, const char *right, char *out, size_t cap) {
    return left[0] == '\0' ? (strlen(right) < cap ? (strcpy(out, right), true) : false)
                           : join_two(left, right, out, cap);
}

static bool within_list(const char *name, const char *const list[]) {
    for (size_t index = 0; list[index] != NULL; index++) {
        const char *pat = list[index];
        size_t len = strlen(pat);
        if (pat[len - 1] == '/') {
            if (strncmp(name, pat, len) == 0) return true;
        } else if (fnmatch(pat, name, 0) == 0) {
            return true;
        }
    }
    return false;
}

static bool is_ident_char(char chr) {
    return isalnum((unsigned char)chr) || chr == '_';
}

static bool is_ws_char(char chr) {
    return chr == ' ' || chr == '\t';
}

static bool is_js_ws(char chr) {
    return is_ws_char(chr) || chr == '\n' || chr == '\r';
}

static bool is_pkg_char(char chr) {
    return islower((unsigned char)chr) || isdigit((unsigned char)chr) || chr == '_' || chr == '/';
}

static const char *skip_ws(const char *pos) {
    while (is_ws_char(*pos)) pos++;
    return pos;
}

static const char *next_line_ptr(const char *cur) {
    const char *eol = strchr(cur, '\n');
    return eol != NULL ? eol + 1 : NULL;
}

static bool is_program_ext(const char *name) {
    return ends_with(name, ".sh") || ends_with(name, ".mjs") || ends_with(name, ".js") ||
           ends_with(name, ".py") || ends_with(name, ".awk") || ends_with(name, ".jq") ||
           ends_with(name, ".bzl");
}

static bool is_script_ext(const char *name) {
    return ends_with(name, ".sh") || ends_with(name, ".py") || ends_with(name, ".awk") || ends_with(name, ".jq");
}

static bool is_of_c(const char *name) {
    return ends_with(name, ".c") || ends_with(name, ".h") || ends_with(name, ".js") || ends_with(name, ".mjs");
}

static void add_fault(const char *msg) {
    size_t len = strlen(msg) + 1;
    if (fault_count >= FAULT_CAP || fault_used + len > FAULT_TEXT_CAP) return;
    fault_offs[fault_count++] = (uint32_t)fault_used;
    memcpy(fault_arena + fault_used, msg, len);
    fault_used += len;
}

static void add_fault_pair(const char *left, const char *right) {
    size_t llen = strlen(left), rlen = strlen(right);
    if (llen + rlen + 1 > sizeof(path_c)) return;
    memcpy(path_c, left, llen);
    memcpy(path_c + llen, right, rlen + 1);
    add_fault(path_c);
}

static size_t read_file_buf(const char *rel, char *buf, size_t cap) {
    if (!join_two(root_dir, rel, path_a, sizeof(path_a))) return 0;
    int handle = open(path_a, O_RDONLY);
    if (handle < 0) return 0;
    size_t total = 0;
    while (total < cap) {
        ssize_t got = read(handle, buf + total, cap - total);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        total += (size_t)got;
    }
    (void)close(handle);
    buf[total] = '\0';
    return total;
}

static int32_t find_exact(const char *path) {
    size_t len = strlen(path);
    uint32_t bucket = fnv_hash(path, len) & HASH_MASK;
    for (int32_t idx = exact_head[bucket]; idx >= 0; idx = files_tab[idx].next_exact) {
        if (files_tab[idx].name_len == len && strcmp(names_arena + files_tab[idx].name_off, path) == 0) return idx;
    }
    return -1;
}

static bool is_up_seg(const char *seg, size_t len) {
    return len == 2 && seg[0] == '.' && seg[1] == '.';
}

static bool join_norm_parts(size_t depth, char *out, size_t cap) {
    size_t pos = 0;
    for (size_t index = 0; index < depth; index++) {
        if (pos > 0 && pos + 1 < cap) out[pos++] = '/';
        if (pos + norm_lens[index] >= cap) return false;
        memcpy(out + pos, norm_parts[index], norm_lens[index]);
        pos += norm_lens[index];
    }
    if (pos == 0 && cap > 1) out[pos++] = '.';
    out[pos] = '\0';
    return true;
}

static bool norm_push(const char *seg, size_t len, size_t *depth) {
    if (len == 1 && seg[0] == '.') return true;
    if (is_up_seg(seg, len) && *depth > 0 && !is_up_seg(norm_parts[*depth - 1], norm_lens[*depth - 1])) {
        (*depth)--;
        return true;
    }
    if (*depth < 64) { norm_parts[*depth] = seg; norm_lens[*depth] = len; (*depth)++; }
    return true;
}

static bool norm_path(const char *input, char *out, size_t cap) {
    size_t depth = 0;
    for (const char *cur = input; *cur != '\0'; ) {
        while (*cur == '/') cur++;
        if (*cur == '\0') break;
        const char *end = cur;
        while (*end != '\0' && *end != '/') end++;
        (void)norm_push(cur, (size_t)(end - cur), &depth);
        cur = end;
    }
    return join_norm_parts(depth, out, cap);
}

static void init_tables(void) {
    for (size_t index = 0; index < HASH_CAP; index++) { exact_head[index] = -1; base_head[index] = -1; }
    for (size_t index = 0; index < DEPTH_CAP; index++) depth_head[index] = -1;
}

static bool has_main_fn(const char *text) {
    for (const char *cur = text; cur != NULL && *cur != '\0'; cur = next_line_ptr(cur)) {
        if (starts_with(cur, "int main(") || starts_with(cur, "EXPORT int main(")) return true;
    }
    return false;
}

static bool is_shebang_prog(const char *name) {
    if (strchr(base_of(name), '.') != NULL) return false;
    return read_file_buf(name, raw_text, 4) >= 2 && raw_text[0] == '#' && raw_text[1] == '!';
}

static bool is_judged_entry(const char *name) {
    if (!within_list(name, product_dirs) || strstr(name, "/tests/") != NULL || is_script_ext(name) || within_list(name, judged_pats)) {
        return within_list(name, judged_pats);
    }
    if (!ends_with(name, ".c")) return true;
    return read_file_buf(name, raw_text, TEXT_CAP) == 0 || !has_main_fn(raw_text);
}

static void classify_file(uint32_t idx) {
    const char *name = names_arena + files_tab[idx].name_off;
    struct stat info;
    if (!join_two(root_dir, name, path_a, sizeof(path_a)) || stat(path_a, &info) != 0 || !S_ISREG(info.st_mode)) return;
    files_tab[idx].flags |= FLAG_FILE;
    if (is_judged_entry(name)) files_tab[idx].flags |= FLAG_JUDGED;
    if (is_program_ext(name) || starts_with(name, ".github/") || is_shebang_prog(name)) files_tab[idx].flags |= FLAG_PROG;
}

static bool add_file(const char *path, size_t len) {
    if (len == 0 || file_count >= MAX_FILES || names_used + len + 1 > ARENA_CAP) return false;
    uint32_t idx = file_count++, off = (uint32_t)names_used;
    memcpy(names_arena + off, path, len);
    names_arena[off + len] = '\0';
    names_used += len + 1;
    const char *base = base_of(names_arena + off);
    uint16_t slashes = 0;
    for (size_t pos = 0; pos < len; pos++) if (path[pos] == '/') slashes++;
    uint32_t ehash = fnv_hash(names_arena + off, len) & HASH_MASK;
    uint32_t bhash = fnv_hash(base, strlen(base)) & HASH_MASK;
    uint16_t dslot = slashes < DEPTH_CAP ? slashes : (DEPTH_CAP - 1);
    files_tab[idx] = (struct file_info){off, (uint32_t)len, (uint32_t)(base - names_arena), 0, slashes, 0, -1, -1,
                                        exact_head[ehash], base_head[bhash], depth_head[dslot]};
    exact_head[ehash] = (int32_t)idx;
    base_head[bhash] = (int32_t)idx;
    depth_head[dslot] = (int32_t)idx;
    classify_file(idx);
    return true;
}

static bool read_all_pipe(int read_fd, size_t *out_len) {
    size_t pos = 0;
    for (;;) {
        ssize_t got = read(read_fd, work_buf + pos, TEXT_CAP - pos);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        pos += (size_t)got;
        if (pos >= TEXT_CAP) return false;
    }
    *out_len = pos;
    return true;
}

static bool wait_git_ok(pid_t child, bool read_ok) {
    int status = 0;
    return read_ok && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool parse_git_list(size_t pos) {
    for (size_t start = 0, idx = 0; idx < pos; idx++) {
        if (work_buf[idx] != '\0') continue;
        if (idx > start && !add_file(work_buf + start, idx - start)) return false;
        start = idx + 1;
    }
    return file_count > 0;
}

static bool load_git_files(void) {
    int pipe_fds[2];
    if (pipe(pipe_fds) != 0) return false;
    pid_t child = fork();
    if (child < 0) return false;
    if (child == 0) {
        (void)dup2(pipe_fds[1], STDOUT_FILENO);
        (void)close(pipe_fds[0]);
        (void)close(pipe_fds[1]);
        char *args[] = {"git", "-C", root_dir, "ls-files", "-z", "--cached", "--others", "--exclude-standard", NULL};
        execvp("git", args);
        _exit(127);
    }
    (void)close(pipe_fds[1]);
    size_t pos = 0;
    bool read_ok = read_all_pipe(pipe_fds[0], &pos);
    (void)close(pipe_fds[0]);
    return wait_git_ok(child, read_ok) && parse_git_list(pos);
}

static bool match_seg_prefix(const char *seg, size_t len, const char *word) {
    size_t wlen = strlen(word);
    return len == wlen && strncmp(seg, word, wlen) == 0;
}

static bool match_seg_dot(const char *seg, size_t len, const char *word) {
    size_t wlen = strlen(word);
    return len > wlen && strncmp(seg, word, wlen) == 0 && seg[wlen] == '.';
}

static bool is_magic_seg(const char *seg, size_t len) {
    if (match_seg_dot(seg, len, "BUCK") || (len >= 5 && strncmp(seg, ".buck", 5) == 0)) return true;
    if (match_seg_prefix(seg, len, "BUCK_TREE") || match_seg_dot(seg, len, "BUCK_TREE")) return true;
    if (match_seg_prefix(seg, len, "TARGETS") || match_seg_dot(seg, len, "TARGETS")) return true;
    return match_seg_prefix(seg, len, "PACKAGE") || match_seg_dot(seg, len, "PACKAGE");
}

static void check_buck_names(void) {
    for (uint32_t idx = 0; idx < file_count; idx++) {
        const char *name = names_arena + files_tab[idx].name_off;
        if (strcmp(name, ".buckconfig") == 0 || strcmp(name, ".buckroot") == 0) continue;
        for (const char *cur = name; *cur != '\0'; ) {
            const char *end = strchr(cur, '/');
            size_t len = end != NULL ? (size_t)(end - cur) : strlen(cur);
            if (is_magic_seg(cur, len)) { add_fault_pair(name, ": Buck2 reads a file of this name by itself; give it another name"); break; }
            if (end == NULL) break;
            cur = end + 1;
        }
    }
}

static uint32_t kind_to_bit(const char *kind) {
    if (strcmp(kind, "lines_open") == 0) return KIND_OPEN;
    if (strcmp(kind, "lines_shut") == 0) return KIND_SHUT;
    if (strcmp(kind, "numbers_max") == 0) return KIND_MAX;
    if (strcmp(kind, "numbers_min") == 0) return KIND_MIN;
    if (strcmp(kind, "judge") == 0) return KIND_JUDGE;
    return strcmp(kind, "sealed") == 0 ? KIND_SEALED : 0;
}

static bool place_in_tree(const char *place) {
    size_t plen = strlen(place);
    for (uint32_t idx = 0; idx < file_count; idx++) {
        const char *name = names_arena + files_tab[idx].name_off;
        if (strcmp(name, place) == 0 || (strncmp(name, place, plen) == 0 && name[plen] == '/')) return true;
    }
    return false;
}

static bool is_valid_place_chars(const char *start, const char *end) {
    for (const char *cur = start; cur < end; cur++) {
        if ((unsigned char)*cur < '!' || (unsigned char)*cur > '~') return false;
    }
    return true;
}

static bool is_valid_kind_chars(const char *kind) {
    if (*kind == '\0') return false;
    for (const char *cur = kind; *cur != '\0'; cur++) {
        if (!((*cur >= 'a' && *cur <= 'z') || *cur == '_')) return false;
    }
    return true;
}

static bool valid_row_line(const char *line, char *place_out, char *kind_out) {
    const char *tab = strchr(line, '\t');
    if (tab == NULL || tab == line || strchr(tab + 1, '\t') != NULL) return false;
    if (!is_valid_place_chars(line, tab) || !is_valid_kind_chars(tab + 1)) return false;
    size_t plen = (size_t)(tab - line);
    if (plen >= PATH_CAP || strlen(tab + 1) >= 32) return false;
    memcpy(place_out, line, plen);
    place_out[plen] = '\0';
    strcpy(kind_out, tab + 1);
    return true;
}

static void record_row(char *cur, uint32_t line_no) {
    uint32_t bit = 0;
    if (!valid_row_line(cur, path_a, kind_buf) || (bit = kind_to_bit(kind_buf)) == 0) {
        int len = snprintf(path_b, sizeof(path_b),
            "tools/guard/files.tsv:%u: tools/guard cannot read this line, and then every change asks the owner. PLACE, a tab, and one of: judge, lines_open, lines_shut, numbers_max, numbers_min, sealed",
            line_no);
        if (len > 0 && (size_t)len < sizeof(path_b)) add_fault(path_b);
    } else if (!place_in_tree(path_a)) {
        int len = snprintf(path_b, sizeof(path_b), "tools/guard/files.tsv:%u: %s is not in the tree", line_no, path_a);
        if (len > 0 && (size_t)len < sizeof(path_b)) add_fault(path_b);
    } else if (row_count < ROWS_MAX && rows_used + strlen(path_a) + 1 <= sizeof(rows_arena)) {
        char *copy = rows_arena + rows_used;
        strcpy(copy, path_a);
        rows_used += strlen(path_a) + 1;
        guard_rows[row_count++] = (struct guard_row){copy, bit};
    }
}

static void load_rows(void) {
    size_t total = read_file_buf("tools/guard/files.tsv", raw_text, TEXT_CAP);
    if (total == 0) { add_fault("tools/guard/files.tsv: missing or empty"); return; }
    if (raw_text[total - 1] != '\n') add_fault("tools/guard/files.tsv: the last line has no end");
    uint32_t non_empty = 0, line_no = 0;
    for (char *cur = raw_text; cur < raw_text + total; ) {
        line_no++;
        char *eol = strchr(cur, '\n');
        size_t len = eol != NULL ? (size_t)(eol - cur) : (size_t)((raw_text + total) - cur);
        if (len > 0 && cur[0] != '#') { non_empty++; cur[len] = '\0'; record_row(cur, line_no); }
        cur = eol != NULL ? eol + 1 : raw_text + total;
    }
    if (non_empty > ROWS_MAX) add_fault("tools/guard/files.tsv: more than 256 rows, tools/guard reads no more");
}

static void assign_row_kinds(void) {
    for (uint32_t idx = 0; idx < file_count; idx++) {
        const char *name = names_arena + files_tab[idx].name_off;
        uint32_t bits = 0;
        for (uint32_t rdx = 0; rdx < row_count; rdx++) {
            const char *place = guard_rows[rdx].place;
            size_t plen = strlen(place);
            if (strcmp(name, place) == 0 || (strncmp(name, place, plen) == 0 && name[plen] == '/')) bits |= guard_rows[rdx].kind_bit;
        }
        files_tab[idx].row_kinds = bits;
    }
}

static bool is_comment_line(const char *lead, const char *end, bool c_style) {
    if (lead >= end) return false;
    if (!c_style) return lead[0] == '#' && !(lead + 1 < end && lead[1] == '!');
    if (lead[0] == '*') return true;
    return lead + 1 < end && lead[0] == '/' && (lead[1] == '/' || lead[1] == '*');
}

static void strip_comments(const char *src, bool c_style, char *out) {
    size_t opos = 0;
    for (const char *cur = src; *cur != '\0'; ) {
        const char *eol = strchr(cur, '\n');
        const char *end = eol != NULL ? eol : cur + strlen(cur);
        const char *lead = skip_ws(cur);
        if (!is_comment_line(lead, end, c_style)) {
            size_t len = (size_t)(end - cur);
            memcpy(out + opos, cur, len);
            opos += len;
        }
        if (eol != NULL) out[opos++] = '\n';
        cur = eol != NULL ? eol + 1 : end;
    }
    out[opos] = '\0';
}

static void add_cur_hit(uint32_t idx) {
    if (cur_mark[idx] == 0) { cur_mark[idx] = 1; cur_hits[cur_hit_count++] = idx; }
}

static void clear_cur_hits(void) {
    for (uint32_t idx = 0; idx < cur_hit_count; idx++) cur_mark[cur_hits[idx]] = 0;
    cur_hit_count = 0;
}

static bool has_dir_pair(const char *path) {
    for (const char *cur = path; *cur != '\0'; ) {
        const char *slash = strchr(cur, '/');
        if (slash == NULL) return false;
        size_t run = 0;
        for (const char *pos = slash - 1; pos >= cur && (isalnum((unsigned char)*pos) || *pos == '_'); pos--) run++;
        if (run >= 2) return true;
        cur = slash + 1;
    }
    return false;
}

static bool has_lower_ext(const char *path) {
    const char *dot = strrchr(path, '.');
    if (dot == NULL || dot[1] == '\0') return false;
    for (const char *pos = dot + 1; *pos != '\0'; pos++) if (*pos < 'a' || *pos > 'z') return false;
    return true;
}

static bool star_match(const char *pat, const char *str);

static bool star_consume(const char *pat, const char *str) {
    while (*pat == '*') pat++;
    if (*pat == '\0') return strchr(str, '/') == NULL;
    while (*str != '\0' && *str != '/') {
        if (star_match(pat, str)) return true;
        str++;
    }
    return star_match(pat, str);
}

static bool star_match(const char *pat, const char *str) {
    while (*pat != '\0' && *str != '\0') {
        if (*pat == '*') return star_consume(pat, str);
        if (*pat++ != *str++) return false;
    }
    while (*pat == '*') pat++;
    return *pat == '\0' && *str == '\0';
}

static void match_glob(const char *pat) {
    if (!has_dir_pair(pat) || !has_lower_ext(pat)) return;
    uint16_t slashes = 0;
    for (const char *pos = pat; *pos != '\0'; pos++) if (*pos == '/') slashes++;
    uint16_t dslot = slashes < DEPTH_CAP ? slashes : (DEPTH_CAP - 1);
    for (int32_t idx = depth_head[dslot]; idx >= 0; idx = files_tab[idx].next_depth) {
        if ((files_tab[idx].flags & FLAG_FILE) == 0 || files_tab[idx].slashes != slashes) continue;
        if (star_match(pat, names_arena + files_tab[idx].name_off)) { add_cur_hit((uint32_t)idx); word_matched = true; }
    }
}

static void match_path(const char *raw_path) {
    if (!norm_path(raw_path, norm_buf, sizeof(norm_buf))) return;
    if (strchr(norm_buf, '*') != NULL) { match_glob(norm_buf); return; }
    int32_t idx = find_exact(norm_buf);
    if (idx >= 0 && (files_tab[idx].flags & FLAG_FILE) != 0) { add_cur_hit((uint32_t)idx); word_matched = true; }
}

static size_t var_span(const char *text, size_t idx) {
    if (text[idx] != '$') return 0;
    if (text[idx + 1] == '{') {
        const char *close = strchr(text + idx + 2, '}');
        return close != NULL ? (size_t)(close - (text + idx)) + 1 : 0;
    }
    size_t len = 1;
    while (is_ident_char(text[idx + len])) len++;
    return len > 1 ? len : 0;
}

static bool expand_vars(const char *raw_word, bool had_dollar) {
    size_t wpos = 0;
    for (size_t idx = 0; raw_word[idx] != '\0' && wpos + 2 < sizeof(word_buf); ) {
        size_t span = had_dollar ? var_span(raw_word, idx) : 0;
        if (span > 0) { word_buf[wpos++] = '*'; idx += span; continue; }
        word_buf[wpos++] = raw_word[idx++];
    }
    word_buf[wpos] = '\0';
    while (wpos > 0 && word_buf[wpos - 1] == '.') word_buf[--wpos] = '\0';
    return wpos > 0;
}

static void match_base_fallback(const char *tail) {
    const char *base = base_of(tail);
    if (!is_program_ext(base) || strchr(base, '*') != NULL) return;
    uint32_t bhash = fnv_hash(base, strlen(base)) & HASH_MASK;
    for (int32_t idx = base_head[bhash]; idx >= 0; idx = files_tab[idx].next_base) {
        if ((files_tab[idx].flags & FLAG_FILE) == 0 || (files_tab[idx].flags & FLAG_JUDGED) != 0) continue;
        if (strcmp(names_arena + files_tab[idx].base_off, base) == 0) add_cur_hit((uint32_t)idx);
    }
}

static void match_parents(const char *folder, const char *tail) {
    strcpy(cur_dir_buf, folder);
    while (cur_dir_buf[0] != '\0') {
        char *sep = strrchr(cur_dir_buf, '/');
        if (sep == NULL) break;
        *sep = '\0';
        if (join_two(cur_dir_buf, tail, path_b, sizeof(path_b))) match_path(path_b);
    }
}

static const char *strip_star_prefix(const char *cleaned) {
    const char *tail = cleaned;
    while (*tail == '*') tail++;
    return (tail != cleaned && *tail == '/') ? tail + 1 : cleaned;
}

static void resolve_word(const char *raw_word, const char *folder) {
    bool had_dollar = strchr(raw_word, '$') != NULL;
    if (!expand_vars(raw_word, had_dollar)) return;
    size_t start = 0;
    if (had_dollar) while (word_buf[start] == '.') start++;
    const char *cleaned = word_buf + start;
    const char *tail = strip_star_prefix(cleaned);
    word_matched = false;
    match_path(tail);
    if (folder[0] != '\0' && join_two(folder, tail, path_b, sizeof(path_b))) match_path(path_b);
    if (tail != cleaned && folder[0] != '\0') match_parents(folder, tail);
    if (!word_matched) match_base_fallback(tail);
}

static bool is_path_char(char chr) {
    return is_ident_char(chr) || strchr(".@${}*/-", chr) != NULL;
}

static bool is_pkg_member(const char *name) {
    if (!ends_with(name, ".c") && !ends_with(name, ".h") && strcmp(base_of(name), "BUCK") != 0) return false;
    return !ends_with(name, "_test.c") && !ends_with(name, "_fuzz.c");
}

static void add_package(const char *folder) {
    size_t flen = strlen(folder);
    if (flen + 2 > sizeof(prefix_buf)) return;
    memcpy(prefix_buf, folder, flen);
    prefix_buf[flen] = '/';
    prefix_buf[flen + 1] = '\0';
    if (within_list(prefix_buf, product_dirs)) return;
    for (uint32_t idx = 0; idx < file_count; idx++) {
        const char *name = names_arena + files_tab[idx].name_off;
        if ((files_tab[idx].flags & FLAG_FILE) != 0 && strncmp(name, prefix_buf, flen + 1) == 0 && is_pkg_member(name)) {
            add_cur_hit(idx);
        }
    }
}

static void replace_cmd_sub(const char *src, char *out) {
    size_t opos = 0;
    for (size_t idx = 0; src[idx] != '\0' && opos + 2 < TEXT_CAP; ) {
        if (src[idx] == '$' && src[idx + 1] == '(') {
            const char *close = strchr(src + idx + 2, ')');
            const char *nested = strchr(src + idx + 2, '(');
            if (close != NULL && (nested == NULL || nested > close)) {
                out[opos++] = '$';
                out[opos++] = 'x';
                idx = (size_t)(close - src) + 1;
                continue;
            }
        }
        out[opos++] = src[idx++];
    }
    out[opos] = '\0';
}

static bool bad_target_prev(char prev) {
    return is_ident_char(prev) || prev == ':' || prev == '/';
}

static void try_target_at(const char *pos) {
    size_t flen = 0;
    while (is_pkg_char(pos[flen]) && flen + 1 < sizeof(tok_buf)) { tok_buf[flen] = pos[flen]; flen++; }
    if (flen == 0 || pos[flen] != ':') return;
    char next_ch = pos[flen + 1];
    if (is_ident_char(next_ch) || next_ch == '.') { tok_buf[flen] = '\0'; add_package(tok_buf); }
}

static void scan_targets(const char *text) {
    for (const char *cur = text; *cur != '\0'; cur++) {
        if (cur[0] != '/' || cur[1] != '/' || (cur > text && bad_target_prev(cur[-1]))) continue;
        try_target_at(cur + 2);
    }
}

static void follow_symlink(const char *name) {
    struct stat info;
    if (!join_two(root_dir, name, path_a, sizeof(path_a)) || lstat(path_a, &info) != 0 || !S_ISLNK(info.st_mode)) return;
    ssize_t got = readlink(path_a, path_b, sizeof(path_b) - 1);
    if (got <= 0) return;
    path_b[got] = '\0';
    if (join_slash(folder_buf, path_b, path_c, sizeof(path_c))) match_path(path_c);
}

static void find_names(uint32_t file_idx) {
    const char *name = names_arena + files_tab[file_idx].name_off;
    dir_of(name, folder_buf, sizeof(folder_buf));
    read_file_buf(name, raw_text, TEXT_CAP);
    strip_comments(raw_text, is_of_c(name), clean_text);
    replace_cmd_sub(clean_text, work_buf);
    for (const char *cur = work_buf; *cur != '\0'; ) {
        if (!is_path_char(*cur)) { cur++; continue; }
        size_t len = 0;
        while (is_path_char(cur[len]) && len + 1 < sizeof(tok_buf)) { tok_buf[len] = cur[len]; len++; }
        tok_buf[len] = '\0';
        if (strchr(tok_buf, '.') != NULL || strchr(tok_buf, '/') != NULL) resolve_word(tok_buf, folder_buf);
        cur += len;
    }
    scan_targets(clean_text);
    follow_symlink(name);
}

static const char *js_import_arg(const char *pos) {
    while (is_js_ws(*pos)) pos++;
    if (*pos == '(') pos++;
    while (is_js_ws(*pos)) pos++;
    return (*pos == '\'' || *pos == '"') && pos[1] == '.' ? pos : NULL;
}

static size_t js_kw_len(const char *text, const char *cur) {
    size_t skip = strncmp(cur, "from", 4) == 0 ? 4 : (strncmp(cur, "import", 6) == 0 ? 6 : 0);
    if (skip == 0 || (cur > text && is_ident_char(cur[-1])) || is_ident_char(cur[skip])) return 0;
    return skip;
}

static void find_loads_js(const char *text, const char *folder) {
    for (const char *cur = text; *cur != '\0'; cur++) {
        size_t skip = js_kw_len(text, cur);
        if (skip == 0) continue;
        const char *pos = js_import_arg(cur + skip);
        if (pos == NULL) continue;
        char quote = *pos++;
        const char *end = strchr(pos, quote);
        if (end == NULL || (size_t)(end - pos) >= sizeof(tok_buf)) continue;
        memcpy(tok_buf, pos, (size_t)(end - pos));
        tok_buf[end - pos] = '\0';
        if (join_slash(folder, tok_buf, path_b, sizeof(path_b))) match_path(path_b);
    }
}

static const char *py_load_arg(const char *cur) {
    if (strncmp(cur, "from", 4) == 0 && is_ws_char(cur[4])) return skip_ws(cur + 5);
    if (strncmp(cur, "import", 6) == 0 && is_ws_char(cur[6])) return skip_ws(cur + 7);
    return NULL;
}

static void find_loads_py(const char *text, const char *folder) {
    for (const char *cur = text; cur != NULL && *cur != '\0'; cur = next_line_ptr(cur)) {
        const char *pos = py_load_arg(skip_ws(cur));
        if (pos == NULL) continue;
        size_t len = 0;
        while ((islower((unsigned char)pos[len]) || isdigit((unsigned char)pos[len]) || pos[len] == '_') && len + 4 < sizeof(tok_buf)) {
            tok_buf[len] = pos[len];
            len++;
        }
        if (len == 0) continue;
        memcpy(tok_buf + len, ".py", 4);
        if (join_slash(folder, tok_buf, path_b, sizeof(path_b))) match_path(path_b);
    }
}

static const char *sh_load_arg(const char *cur) {
    if (strncmp(cur, "source", 6) == 0 && is_ws_char(cur[6])) return skip_ws(cur + 7);
    if (cur[0] == '.' && is_ws_char(cur[1])) return skip_ws(cur + 2);
    return NULL;
}

static bool is_sh_tok_end(char chr) {
    return chr == '\0' || is_js_ws(chr) || chr == '"' || chr == ';';
}

static void find_loads_sh(const char *text, const char *folder) {
    for (const char *cur = text; cur != NULL && *cur != '\0'; cur = next_line_ptr(cur)) {
        const char *pos = sh_load_arg(skip_ws(cur));
        if (pos == NULL) continue;
        if (*pos == '"') pos++;
        size_t len = 0;
        while (!is_sh_tok_end(pos[len]) && len + 1 < sizeof(tok_buf)) { tok_buf[len] = pos[len]; len++; }
        if (len > 0) { tok_buf[len] = '\0'; resolve_word(tok_buf, folder); }
    }
}

static void find_loads(uint32_t file_idx) {
    const char *name = names_arena + files_tab[file_idx].name_off;
    dir_of(name, folder_buf, sizeof(folder_buf));
    read_file_buf(name, raw_text, TEXT_CAP);
    strip_comments(raw_text, is_of_c(name), clean_text);
    if (ends_with(name, ".js") || ends_with(name, ".mjs")) find_loads_js(clean_text, folder_buf);
    else if (ends_with(name, ".py")) find_loads_py(clean_text, folder_buf);
    else if (ends_with(name, ".sh") || strchr(base_of(name), '.') == NULL) find_loads_sh(clean_text, folder_buf);
}

static int cmp_file_idx(const void *left, const void *right) {
    uint32_t idx_a = *(const uint32_t *)left, idx_b = *(const uint32_t *)right;
    return strcmp(names_arena + files_tab[idx_a].name_off, names_arena + files_tab[idx_b].name_off);
}

static void enqueue_hits(uint32_t caller_idx, size_t *qtail) {
    for (uint32_t hdx = 0; hdx < hit_count; hdx++) hit_mark[hit_buf[hdx]] = 0;
    hit_count = 0;
    for (uint32_t hdx = 0; hdx < cur_hit_count; hdx++) {
        uint32_t target = cur_hits[hdx];
        if (target != caller_idx && hit_mark[target] == 0) { hit_mark[target] = 1; hit_buf[hit_count++] = target; }
    }
    for (uint32_t hdx = 0; hdx < hit_count; hdx++) {
        uint32_t next = hit_buf[hdx];
        if ((files_tab[next].flags & FLAG_QUEUED) != 0) continue;
        files_tab[next].flags |= FLAG_QUEUED;
        files_tab[next].caller = (int32_t)caller_idx;
        queue_buf[(*qtail)++] = next;
    }
}

static bool should_follow(uint32_t idx, const char *name) {
    if (!starts_with(name, "tools/guard/tests/names_every_check") && (files_tab[idx].flags & FLAG_PROG) != 0) return true;
    return strcmp(base_of(name), "BUCK") == 0 && (files_tab[idx].flags & FLAG_JUDGED) == 0;
}

static void walk_calls(void) {
    size_t qhead = 0, qtail = 0;
    for (uint32_t pos = 0; pos < file_count; pos++) {
        uint32_t idx = sorted_idx[pos];
        if ((files_tab[idx].flags & FLAG_FILE) != 0 && starts_with(names_arena + files_tab[idx].name_off, ".github/")) {
            files_tab[idx].flags |= FLAG_QUEUED;
            queue_buf[qtail++] = idx;
        }
    }
    while (qhead < qtail) {
        uint32_t idx = queue_buf[qhead++];
        files_tab[idx].flags |= FLAG_CALLED;
        const char *name = names_arena + files_tab[idx].name_off;
        if (!should_follow(idx, name)) continue;
        clear_cur_hits();
        find_names(idx);
        if (starts_with(name, ".github/")) for (uint32_t hdx = 0; hdx < cur_hit_count; hdx++) if (cur_hits[hdx] != idx) files_tab[cur_hits[hdx]].flags |= FLAG_NAMED;
        find_loads(idx);
        enqueue_hits(idx, &qtail);
    }
}

static void walk_loaded(void) {
    size_t lhead = 0, ltail = 0;
    for (uint32_t pos = 0; pos < file_count; pos++) {
        uint32_t idx = sorted_idx[pos];
        if ((files_tab[idx].flags & FLAG_CALLED) != 0 && (files_tab[idx].flags & FLAG_PROG) != 0 &&
            (files_tab[idx].row_kinds & (KIND_SEALED | KIND_JUDGE)) != 0) lqueue_buf[ltail++] = idx;
    }
    while (lhead < ltail) {
        uint32_t idx = lqueue_buf[lhead++];
        clear_cur_hits();
        find_loads(idx);
        for (uint32_t hdx = 0; hdx < cur_hit_count; hdx++) {
            uint32_t next = cur_hits[hdx];
            if (next != idx && (files_tab[next].flags & FLAG_LOADED) == 0) {
                files_tab[next].flags |= FLAG_LOADED;
                files_tab[next].loader = (int32_t)idx;
                lqueue_buf[ltail++] = next;
            }
        }
    }
}

static void report_loaded_fault(const char *name, uint32_t loader_idx) {
    int len = snprintf(path_b, sizeof(path_b), "%s: no sealed row, and %s, which has one, loads it", name, names_arena + files_tab[loader_idx].name_off);
    if (len > 0 && (size_t)len < sizeof(path_b)) add_fault(path_b);
}

static void report_unplaced(const char *name, int32_t caller_idx) {
    const char *caller = caller_idx >= 0 ? names_arena + files_tab[caller_idx].name_off : "the jobs";
    int len = snprintf(path_b, sizeof(path_b), "%s: no place; %s names it", name, caller);
    if (len > 0 && (size_t)len < sizeof(path_b)) add_fault(path_b);
}

static bool is_exempt_file(const char *name, uint32_t own) {
    return (own & (KIND_SEALED | KIND_JUDGE)) != 0 || strcmp(name, "tools/guard/files.tsv") == 0 || strcmp(name, "gate") == 0;
}

static bool is_row_satisfied(uint32_t own, bool prog) {
    return own != 0 && (!prog || (own & KIND_SHUT) != 0);
}

static bool is_job_test(uint16_t flags, const char *name) {
    return (flags & FLAG_NAMED) != 0 && fnmatch("*_test.*", name, 0) == 0;
}

static void judge_one(uint32_t idx) {
    const char *name = names_arena + files_tab[idx].name_off;
    uint32_t own = files_tab[idx].row_kinds;
    uint16_t flags = files_tab[idx].flags;
    bool prog = (flags & FLAG_PROG) != 0, jud = (flags & FLAG_JUDGED) != 0;
    if (is_exempt_file(name, own)) return;
    if ((flags & FLAG_LOADED) != 0 && prog && !jud) { report_loaded_fault(name, (uint32_t)files_tab[idx].loader); return; }
    if (is_row_satisfied(own, prog)) return;
    if (is_job_test(flags, name)) { add_fault_pair(name, ": no row, and a job calls it by itself"); return; }
    if (!jud && !within_list(name, read_pats)) report_unplaced(name, files_tab[idx].caller);
}

static void judge_called(void) {
    for (uint32_t pos = 0; pos < file_count; pos++) {
        if ((files_tab[sorted_idx[pos]].flags & FLAG_CALLED) != 0) judge_one(sorted_idx[pos]);
    }
}

int main(int count, char *words[]) {
    const char *root = count > 1 ? words[1] : ".";
    size_t rlen = strlen(root);
    if (rlen == 0 || rlen >= sizeof(root_dir)) { fprintf(stderr, "names_every_check: invalid root\n"); return 1; }
    memcpy(root_dir, root, rlen + 1);
    init_tables();
    if (!load_git_files()) { fprintf(stderr, "names_every_check: git ls-files failed or empty tree\n"); return 1; }
    check_buck_names();
    load_rows();
    assign_row_kinds();
    for (uint32_t idx = 0; idx < file_count; idx++) sorted_idx[idx] = idx;
    qsort(sorted_idx, file_count, sizeof(uint32_t), cmp_file_idx);
    walk_calls();
    walk_loaded();
    judge_called();
    for (uint32_t idx = 0; idx < fault_count; idx++) printf("%s\n", fault_arena + fault_offs[idx]);
    if (fault_count > 0) {
        printf("names_every_check: %u faults. A file that judges the changes of others needs its own line in tools/guard/files.tsv: its path, a tab, sealed.\n", fault_count);
        printf("An agent does not write that line, does not rename the file for this test and does not change the tables above: it names the line in its result\n");
        printf("(open_questions), and the change waits for a second reader or the owner. brief.md says the same.\n");
        return 1;
    }
    printf("names_every_check: every file that a check calls has its place\n");
    return 0;
}

#define _GNU_SOURCE 1

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/fallback/fallback.h"

enum { codepoint_letter = 0x41, codepoint_unassigned = 0x10FFFF, codepoint_tiny = 0x01 };

static struct font_face face;

const char *__lsan_default_suppressions(void);
const char *__lsan_default_options(void);

const char *__lsan_default_options(void) {
    return "print_suppressions=0";
}

const char *__lsan_default_suppressions(void) {
    return "leak:libfontconfig.so\nleak:libexpat.so\n";
}

static bool open_match(const FallbackMatch *match) {
    struct stat facts;
    int file = open(match->path, O_RDONLY | O_CLOEXEC);
    bool sized = file >= 0 && fstat(file, &facts) == 0 && facts.st_size > 0 && facts.st_size < INT32_MAX;
    void *bytes = sized ? mmap(NULL, (size_t)facts.st_size, PROT_READ, MAP_PRIVATE, file, 0) : MAP_FAILED;
    if (file >= 0) {
        close(file);
    }
    return bytes != MAP_FAILED && font_open(&face, bytes, (uint32_t)facts.st_size);
}

static void unassigned_codepoints_have_no_face(ctest_t *test) {
    FallbackMatch match;
    CHECK(test, !fallback_lookup(codepoint_unassigned, &match));
}

static void a_found_face_is_a_file(ctest_t *test) {
    FallbackMatch match = {{0}, 0};
    if (!fallback_lookup(codepoint_letter, &match)) {
        return;
    }
    CHECK(test, match.path[0] == '/' && match.index >= 0);
    CHECK(test, access(match.path, R_OK) == 0);
}

static void a_readable_face_draws_its_letter(ctest_t *test) {
    FallbackMatch match = {{0}, 0};
    if (!fallback_lookup(codepoint_letter, &match) || match.index != 0 || !open_match(&match)) {
        return;
    }
    CHECK(test, fallback_usable(&face, codepoint_letter));
    CHECK(test, !fallback_usable(&face, codepoint_tiny));
}

CTEST_SUITE("linux_fallback", {"unassigned_codepoints_have_no_face", unassigned_codepoints_have_no_face},
            {"a_found_face_is_a_file", a_found_face_is_a_file}, {"a_readable_face_draws_its_letter", a_readable_face_draws_its_letter})

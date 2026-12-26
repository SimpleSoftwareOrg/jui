#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "platform/native/save/save.h"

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

CTEST_SUITE("save", {"the_folder_is_the_download_folder_or_home_downloads", the_folder_is_the_download_folder_or_home_downloads},
            {"a_name_cannot_leave_the_folder", a_name_cannot_leave_the_folder}, {"chunks_become_one_file", chunks_become_one_file})

#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "internal.h"
#include "platform/android/agent/agent.h"
#include "platform/android/fetch/fetch.h"

enum cache_constants { cache_directory_mode = 0700, cache_file_mode = 0600 };

struct cache_state {
    char directory[android_path_bytes];
    char path[android_path_bytes];
    char temporary[android_path_bytes];
    char remote[android_path_bytes];
    char saves[android_path_bytes];
};

static struct cache_state cache;

static bool exception_cleared(JNIEnv *env, const char *what) {
    if (!(*env)->ExceptionCheck(env)) {
        return false;
    }
    (*env)->ExceptionClear(env);
    android_note(what, 0, 0);
    return true;
}

static jstring cache_path_of(JNIEnv *env, jobject activity) {
    jclass activity_class = (*env)->GetObjectClass(env, activity);
    jmethodID directory_of = (*env)->GetMethodID(env, activity_class, "getCacheDir", "()Ljava/io/File;");
    jobject file = directory_of == NULL ? NULL : (*env)->CallObjectMethod(env, activity, directory_of);
    jclass file_class = file == NULL ? NULL : (*env)->GetObjectClass(env, file);
    jmethodID absolute = file_class == NULL ? NULL : (*env)->GetMethodID(env, file_class, "getAbsolutePath", "()Ljava/lang/String;");
    jobject path = absolute == NULL ? NULL : (*env)->CallObjectMethod(env, file, absolute);
    return exception_cleared(env, "cache directory unknown") ? NULL : (jstring)path;
}

static bool join(char *target, const char *first, const char *second) {
    int written = snprintf(target, android_path_bytes, "%s/%s", first, second);
    return written > 0 && written < android_path_bytes;
}

static void make_saves(const char *base) {
    if (!join(cache.saves, base, "saves") || (mkdir(cache.saves, cache_directory_mode) != 0 && errno != EEXIST)) {
        android_note("save cache directory not made", errno, 0);
        cache.saves[0] = 0;
    }
}

const char *android_cache_saves(void) {
    return cache.saves;
}

bool android_cache_start(ANativeActivity *activity) {
    JNIEnv *env = activity->env;
    jstring path = cache_path_of(env, activity->clazz);
    const char *chars = path == NULL ? NULL : (*env)->GetStringUTFChars(env, path, NULL);
    if (chars == NULL) {
        (void)exception_cleared(env, "cache directory unreadable");
        return false;
    }
    bool joined = join(cache.directory, chars, "fonts");
    make_saves(chars);
    (*env)->ReleaseStringUTFChars(env, path, chars);
    if (!joined || (mkdir(cache.directory, cache_directory_mode) != 0 && errno != EEXIST)) {
        android_note("font cache directory not made", errno, 0);
        return false;
    }
    return true;
}

bool android_map_file(const char *path, struct android_mapped *mapped) {
    int descriptor = open(path, O_RDONLY | O_CLOEXEC);
    if (descriptor < 0) {
        return false;
    }
    struct stat status;
    bool sized = fstat(descriptor, &status) == 0 && status.st_size > 0 && (uint64_t)status.st_size <= UINT32_MAX;
    void *memory = sized ? mmap(NULL, (size_t)status.st_size, PROT_READ, MAP_PRIVATE, descriptor, 0) : MAP_FAILED;
    if (close(descriptor) != 0) {
        android_note("font file close failed", 0, 0);
    }
    if (memory == MAP_FAILED) {
        return false;
    }
    mapped->base = memory;
    mapped->bytes = memory;
    mapped->size = (uint32_t)status.st_size;
    return true;
}

void android_unmap(struct android_mapped *mapped) {
    if (mapped->base != NULL && munmap(mapped->base, mapped->size) != 0) {
        android_note("font unmap failed", errno, 0);
    }
    *mapped = (struct android_mapped){0};
}

static bool verified(const struct android_chunk *chunk, const uint8_t *bytes, uint32_t length) {
    uint8_t digest[fetch_digest_bytes];
    fetch_sha256(bytes, length, digest);
    return fetch_digest_is(digest, chunk->digest) && fetch_name_matches(chunk->name, digest);
}

static bool write_all(int descriptor, const uint8_t *bytes, uint32_t length) {
    uint32_t written = 0;
    while (written < length) {
        ssize_t count = write(descriptor, bytes + written, length - written);
        if (count <= 0) {
            return false;
        }
        written += (uint32_t)count;
    }
    return fsync(descriptor) == 0;
}

static bool store(const AgentBody *body) {
    int descriptor = open(cache.temporary, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, cache_file_mode);
    if (descriptor < 0) {
        return false;
    }
    bool written = write_all(descriptor, body->bytes, body->length);
    bool closed = close(descriptor) == 0;
    if (written && closed && rename(cache.temporary, cache.path) == 0) {
        return true;
    }
    if (unlink(cache.temporary) != 0) {
        android_note("font temporary not removed", errno, 0);
    }
    return false;
}

static bool cached(const struct android_chunk *chunk, struct android_mapped *mapped) {
    if (!android_map_file(cache.path, mapped)) {
        return false;
    }
    if (verified(chunk, mapped->bytes, mapped->size)) {
        android_note_text("font chunk cached", (const uint8_t *)chunk->name, (uint32_t)strlen(chunk->name), mapped->size);
        return true;
    }
    android_unmap(mapped);
    android_note_text("font chunk cache stale", (const uint8_t *)chunk->name, (uint32_t)strlen(chunk->name), 0);
    return false;
}

static bool fetched(const struct android_chunk *chunk, struct android_mapped *mapped) {
    AgentBody body;
    if (!join(cache.remote, "/fonts", chunk->name) || !agent_fetch(cache.remote, &body)) {
        return false;
    }
    if (!verified(chunk, body.bytes, body.length)) {
        android_note_text("font chunk hash differs", (const uint8_t *)chunk->name, (uint32_t)strlen(chunk->name), body.length);
        return false;
    }
    if (!store(&body) || !android_map_file(cache.path, mapped)) {
        android_note_text("font chunk not stored", (const uint8_t *)chunk->name, (uint32_t)strlen(chunk->name), errno);
        return false;
    }
    android_note_text("font chunk fetched", (const uint8_t *)chunk->name, (uint32_t)strlen(chunk->name), body.length);
    return true;
}

bool android_chunk_load(const struct android_chunk *chunk, struct android_mapped *mapped) {
    bool named = cache.directory[0] != 0 && join(cache.path, cache.directory, chunk->name) && join(cache.temporary, cache.directory, "fetching");
    if (!named) {
        return false;
    }
    return cached(chunk, mapped) || fetched(chunk, mapped);
}

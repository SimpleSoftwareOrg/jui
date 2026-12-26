#define _GNU_SOURCE 1

#include <android/looper.h>
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <unistd.h>

#include "internal.h"

void android_lock(pthread_mutex_t *mutex) {
    if (pthread_mutex_lock(mutex) != 0) {
        android_note("lock failed", 0, 0);
    }
}

void android_unlock(pthread_mutex_t *mutex) {
    if (pthread_mutex_unlock(mutex) != 0) {
        android_note("unlock failed", 0, 0);
    }
}

bool android_listen(int *ends, ALooper_callbackFunc heard) {
    ALooper *looper = ALooper_forThread();
    if (looper == NULL || pipe2(ends, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    return ALooper_addFd(looper, ends[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, heard, NULL) == 1;
}

void android_listen_end(int *ends) {
    ALooper *looper = ALooper_forThread();
    if (looper != NULL && ends[0] >= 0) {
        (void)ALooper_removeFd(looper, ends[0]);
    }
    for (uint32_t end = 0; end < android_pipe_ends; end++) {
        if (ends[end] >= 0 && close(ends[end]) != 0) {
            android_note("pipe close failed", end, 0);
        }
        ends[end] = -1;
    }
}

void android_signal(int descriptor, uint8_t request) {
    if (descriptor >= 0 && write(descriptor, &request, sizeof request) != (ssize_t)sizeof request) {
        android_note("ime request dropped", request, 0);
    }
}

void android_queue_post(struct android_queue *queue, const struct lifecycle_event *event, const bool *running) {
    while (*running && queue->mailbox.count >= lifecycle_mailbox_cap) {
        if (pthread_cond_wait(&queue->handled_signal, &queue->lock) != 0) {
            android_note("condition wait failed", 0, 0);
        }
    }
    if (*running && lifecycle_post(&queue->mailbox, event)) {
        queue->posted++;
        (void)pthread_cond_signal(&queue->wake);
    }
}

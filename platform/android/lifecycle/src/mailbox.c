#include "platform/android/lifecycle/lifecycle.h"

void lifecycle_mailbox_reset(struct lifecycle_mailbox *mailbox) {
    *mailbox = (struct lifecycle_mailbox){0};
}

bool lifecycle_post(struct lifecycle_mailbox *mailbox, const struct lifecycle_event *event) {
    if (mailbox->count >= lifecycle_mailbox_cap) {
        mailbox->dropped++;
        return false;
    }
    uint32_t slot = (mailbox->head + mailbox->count) % lifecycle_mailbox_cap;
    mailbox->events[slot] = *event;
    mailbox->count++;
    return true;
}

bool lifecycle_take(struct lifecycle_mailbox *mailbox, struct lifecycle_event *event) {
    if (mailbox->count == 0) {
        return false;
    }
    *event = mailbox->events[mailbox->head];
    mailbox->head = (mailbox->head + 1) % lifecycle_mailbox_cap;
    mailbox->count--;
    return true;
}

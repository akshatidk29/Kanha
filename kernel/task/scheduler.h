#ifndef KANHA_SCHEDULER_H
#define KANHA_SCHEDULER_H

#include "task/thread.h"

struct ThreadWaitQueue {
    struct Thread *head;
};

void schedulerTimer(void);
void schedulerInitialize(void);
void readyThreadsPush(struct Thread *thread);
void schedulerTerminateThread(struct Thread *thread);

// Hold interrupts disabled across the condition check and the wait or wake.
void schedulerBlock(struct ThreadWaitQueue *queue);
void schedulerWakeAll(struct ThreadWaitQueue *queue);

struct Thread *scheduledThread(void);

void yield(void);

#endif

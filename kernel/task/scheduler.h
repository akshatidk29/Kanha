#ifndef KANHA_SCHEDULER_H
#define KANHA_SCHEDULER_H

#include "task/thread.h"

void schedulerTimer(void);
void schedulerInitialize(void);
void readyThreadsPush(struct Thread *thread);
void schedulerTerminateThread(struct Thread *thread);

struct Thread *scheduledThread(void);

void yield(void);

#endif

#ifndef KANHA_SCHEDULER_POLICY_H
#define KANHA_SCHEDULER_POLICY_H

#include "task/thread.h"

struct SchedulerPolicy {
    struct Thread *(*pickNext)(struct Thread *ready);
    int (*shouldPreempt)(uint32_t tick);
    uint32_t id;
};

static inline struct Thread *schedulerFifoNext(struct Thread *ready) {
    return ready;
}

extern const struct SchedulerPolicy schedulerRoundRobin;
extern const struct SchedulerPolicy schedulerFcfs;

#endif

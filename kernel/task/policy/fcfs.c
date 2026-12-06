#include "task/policy.h"

static int fcfsShouldPreempt(uint32_t tick) {
    (void)tick;
    return 0;
}

const struct SchedulerPolicy schedulerFcfs = {
    .pickNext = schedulerFifoNext,
    .shouldPreempt = fcfsShouldPreempt,
    .id = 1,
};

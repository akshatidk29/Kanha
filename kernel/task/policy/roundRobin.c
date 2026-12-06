#include "task/policy.h"

#define TIME_QUANTUM 100

static int rrShouldPreempt(uint32_t tick) {
    return tick % TIME_QUANTUM == 0;
}

const struct SchedulerPolicy schedulerRoundRobin = {
    .pickNext = schedulerFifoNext,
    .shouldPreempt = rrShouldPreempt,
    .id = 0,
};

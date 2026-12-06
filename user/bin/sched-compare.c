#include "stdio.h"
#include "ulib.h"

#define SLEEP_MS 50
#define CPU_STEPS 12000000u

static void runCpuWork(void) {
    for (volatile uint32_t step = 0; step < CPU_STEPS; step++) {
    }
}

int main(void) {
    int sleeper = fork();
    if (sleeper < 0) {
        printf("sched-compare: could not fork sleeper\n");
        return 1;
    }
    if (sleeper == 0) {
        sleep(SLEEP_MS);
        puts("sched-compare: sleeper done");
        return 0;
    }
    printf("sched-compare: sleeper pid %d\n", sleeper);
    yield();

    int worker = fork();
    if (worker == 0) {
        runCpuWork();
        puts("sched-compare: cpu-b done");
        return 0;
    }
    if (worker < 0) {
        printf("sched-compare: could not fork cpu-b\n");
        waitpid(sleeper, NULL, 0);
        return 1;
    }
    printf("sched-compare: cpu-b pid %d\n", worker);
    runCpuWork();
    puts("sched-compare: cpu-a done");

    int workerStatus, sleeperStatus;
    int workerResult = waitpid(worker, &workerStatus, 0);
    int sleeperResult = waitpid(sleeper, &sleeperStatus, 0);
    if (workerResult != worker || sleeperResult != sleeper || workerStatus || sleeperStatus)
        return 1;

    puts("sched-compare: complete");
    return 0;
}

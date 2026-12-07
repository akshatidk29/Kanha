# Lab 5 · Timer interrupts and scheduling

Two runnable tasks can take turns because a task yields or because the timer gives the scheduler a chance to switch. Use the same two-process workload in both cases.

**Practice.** [Exercise 5 · Separate sleep time from ready time](<exercises/Exercise 05.md>)

Use the default round-robin build (`-DKANHA_SCHEDULER=rr`) for this lab.

**Predict.** If both workers remove `yield()` and keep doing CPU work, can the child still run before the parent finishes its work? Does every timer interrupt reach the context switch?

## Part A · Compare yielding with preemption

Create `user/bin/sched-demo.c` in your lab working copy.

```c
#include "stdio.h"
#include "ulib.h"

int main(void) {
    int child = fork();
    if (child < 0)
        return 1;

    for (int round = 1; round <= 3; ++round) {
        printf("%s round %d\n", child ? "parent" : "child", round);
        for (volatile unsigned work = 0; work < 15000000u; ++work) {
        }
        yield();
    }

    if (child)
        return waitpid(child, 0, 0) == child ? 0 : 1;
    return 0;
}
```

In [CMakeLists.txt](../../CMakeLists.txt), add `build_user_program(sched-demo)` next to `build_user_program(fault)` inside the teaching-only block. With QEMU stopped, run `lab-reset` to rebuild and install the program, then launch `lab-run` and enter `sched-demo` at the Kanha prompt.

Record the output and find the parent and child PIDs using the fork and reap records from Lab 2. Save the console and copy `build/labs/lab-trace.log` to `with-yield.trace` before the next launch. Remove `yield()` from the worker loop, rerun the experiment with a fresh teaching image, and compare the output. The parent also calls `waitpid` after its own loop, so child output that appears only after the parent's final round is insufficient evidence of preemption during the loop.

## Part B · Follow a timer-driven switch

In [scheduler.c](../../kernel/task/scheduler.c), locate the `sched-quantum` event at the periodic timer decision and the `sched-dispatch` event just before `switchContext`. The first event shows the running thread at the timer decision. The second shows the incoming thread. A `sched-ready` record can show the outgoing thread joining the end of the ready queue.

Run the CPU-bound version again. Filter the trace to find the periodic decision and the observed handoff.

```sh
awk '$2 ~ /^(sched-quantum|sched-ready|sched-dispatch|process-exit|process-reaped)$/' \
    build/labs/lab-trace.log
```

Sketch one observed path from [the PIT interrupt handler](../../kernel/arch/x86/hardware/timer.c) through `schedulerTimer` and `yield` to [the assembly context switch](../../kernel/task/switch.asm). A quantum event marks a scheduling opportunity and can occur when the current task has no runnable successor. A dispatch records a handoff, including handoffs to or from idle. Use TID 0 to identify the idle thread.

**Stretch.** In [the round-robin module](../../kernel/task/policy/roundRobin.c), change `TIME_QUANTUM` from 100 to 25 and repeat the same CPU-bound workload. Predict the spacing between periodic decision opportunities in ticks. If the workload finishes before either worker is preempted, increase the same loop bound in both runs. Use the trace to compare event order and tick spacing.

## Part C · Measure elapsed guest time

With QEMU stopped, save any traces or guest files you need, then run `lab-reset` and `lab-run` to install the timing programs. Predict what will change when you request 150 ms of sleep instead of 50 ms. Run these commands at the Kanha prompt.

```text
time sleepdemo 50
time sleepdemo 150
```

`time` reports ticks from just before it forks until it has reaped the child. That interval includes loading the command, sleeping, waiting to run, and exiting. At the nominal PIT rate of 1000 Hz, one delivered tick represents about 1 ms of guest time. The result has tick granularity and can vary between runs. Compare guest ticks within the experiment.

```sh
awk '$2 ~ /^thread-(sleep|wake|resume)$/' build/labs/lab-trace.log
```

Match each set of records by `tid`. The `pid` on `thread-wake` belongs to the process interrupted by the timer. Subtract the sleep tick from the wake tick to measure the time until the task becomes runnable. Subtract the wake tick from the resume tick to measure how long it then waits for the CPU. Compare their sum with the elapsed ticks printed by `time` and explain where the other ticks can come from. The trace shows the low 32 bits of the guest clock. The [user timer library](../../user/lib/timer.h) reads the full 64-bit count through `SYS_TIMER_TICKS`.

**Submit** the two console runs from Part A, one annotated timer-to-switch sequence from Part B, and the two timing results from Part C. Explain how you distinguished a voluntary yield, a periodic scheduling opportunity, and a context switch. For each timing result, identify when the task became runnable and when it ran again.

[Previous lab](<Lab 04.md>) · [Lab index](README.md) · [Next lab](<Lab 06.md>)

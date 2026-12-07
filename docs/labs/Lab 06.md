# Lab 6 · Compare scheduling policies

Run the same workload under round robin (RR) and first-come, first-served (FCFS). Use guest ticks to explain the effect of timer preemption on two CPU-bound workers and a sleeping task.

**Practice.** [Exercise 6 · Identify the scheduler from its decisions](<exercises/Exercise 06.md>)

## Part A · Predict and run

Read [sched-compare.c](../../user/bin/sched-compare.c). CPU-A forks a sleeper, yields so it can start, and then forks CPU-B. Both CPU workers execute the same bounded loop. The sleeper asks for 50 ms and then exits once it gets CPU time again.

**Predict.** Which policy can dispatch CPU-B before CPU-A finishes its loop? When the sleeper wakes, will it run immediately under either policy? Sketch the ready queue at the moment the timer makes the sleeper runnable.

From the repository root, configure and run both teaching builds.

```sh
cmake -S . -B build/rr -DKANHA_TEACHING=ON -DKANHA_SCHEDULER=rr
cmake --build build/rr --parallel --target lab-schedule
cmake -S . -B build/fcfs -DKANHA_TEACHING=ON -DKANHA_SCHEDULER=fcfs
cmake --build build/fcfs --parallel --target lab-schedule
```

Each run saves `summary.txt`, `scheduling.console`, and `scheduling.trace` in its build directory under `lab-schedule/`. The target boots with a temporary copy of the teaching disk and uses the same QEMU instruction-counted clock for both policies. The outputs report delivered guest ticks for this workload in the configured guest.

## Part B · Explain a difference from the trace

Find the sleeper and CPU-B PIDs in the console, then use each PID's first `sched-dispatch` record to identify its TID. Match events by TID. The automatic `pid` field on `sched-ready` belongs to the process that was running when the target entered the queue.

```sh
awk '$2 ~ /^(sched-(policy|ready|dispatch|quantum)|thread-(sleep|wake|resume))$/' \
    build/rr/lab-schedule/scheduling.trace
```

Repeat the filter for FCFS. In each recording, write down the following differences in ticks.

- **CPU-B first response** = first dispatch tick − first ready tick.
- **Sleeper first response** = first dispatch tick − first ready tick.
- **Sleeper ready wait after waking** = resume tick − wake tick.

Compare CPU-B's first dispatch with CPU-A's `waitpid` call (`syscall-enter` with `number=10` and CPU-B's PID as `arg`). In RR, connect one `sched-quantum` record to CPU-A being requeued. In FCFS, find the sleeper's wake event while a worker is running and explain when the next handoff occurs. Both policies select the oldest ready task and share the sleep queue and context switch. RR adds a periodic scheduling opportunity every 100 ticks. In FCFS, the task runs until it yields, blocks, or exits.

## Part C · Add a priority policy

Read [the policy interface](../../kernel/task/policy.h), the [RR module](../../kernel/task/policy/roundRobin.c), and the [FCFS module](../../kernel/task/policy/fcfs.c). Add a module for a non-preemptive policy. For this exercise, treat odd TIDs as higher priority. Walk the ready list and select the first odd TID, or return the head if every TID is even. Keep arrival order within each priority. The scheduler owns the queue and changes task state. The selection function reads the list and returns its choice.

Declare your policy in `policy.h`, give it ID 2, and add its source and `schedulerPolicy_priority` entry in [CMakeLists.txt](../../CMakeLists.txt). Build with `-DKANHA_SCHEDULER=priority` in a fresh build directory and run `lab-schedule` again. Choose one dispatch when several tasks were ready and explain which TID was picked. If a high-priority task is always ready, describe how that could affect a lower-priority task.

**Submit** your prediction, the two built-in policy summaries, and annotated trace records that explain a difference in CPU-B response and sleeper wait. Include the priority policy and one trace excerpt if you complete Part C.

[Previous lab](<Lab 05.md>) · [Lab index](README.md) · [Next lab](<Lab 07.md>)

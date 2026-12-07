# Exercise 6 · Identify the scheduler from its decisions

Complete [Lab 6](<../Lab 06.md>) before starting.

Two boots ran the same workload, but their policy labels were removed. Identify which boot used round robin and which used first-come, first-served. Use a scheduling decision that would distinguish the policies even if timing changed between runs.

## Collect the evidence

Use the `scheduling.trace` and `scheduling.console` pairs under `lab-schedule/` in the two builds from Lab 6. Ask a partner or instructor to give you lettered copies with the `sched-policy` rows removed from each trace. Working alone, make the same copies and use the original labels to check your reasoning after writing it down.

## Investigate

1. Use a fork return or the recorded console PID to identify CPU-B. Calculate its first-ready to first-dispatch interval in both runs.
2. Find one scheduling decision that establishes which recording is round robin. In the other recording, locate CPU-A’s first `waitpid` for CPU-B (`syscall-enter` with `number=10` and `arg` equal to CPU-B's PID). Compare its sequence number with CPU-B’s first dispatch.
3. Compute the sleeper’s wake-to-resume interval in each trace using the timing distinction from Lab 5. Explain why observing a wakeup by itself cannot identify the policy.

**Submit** the two labels, a table of four intervals, and two cited trace subsequences. Base the labels on ordering evidence because exact tick differences vary with the run.

[Back to Lab 6](<../Lab 06.md>) · [Exercise index](README.md) · [Lab index](../README.md)

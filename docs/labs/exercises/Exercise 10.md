# Exercise 10 · Find a workload where FIFO wins

Complete [Lab 10](<../Lab 10.md>) before starting.

A benchmark favors LRU over FIFO. A reviewer asks whether changing a single request can reverse the result with the same cache size, filesystem, and disk. Make that controlled change and account for every extra disk read.

## Collect the evidence

Save the original traces. Make the change in a disposable working copy, or restore the starter source after both runs. In `kernel/fs/cacheDemo.c`, change the last element of `extra` from `DEMO_FIRST_BLOCK` to `DEMO_FIRST_BLOCK + 1`. The final three requests become **64, 96, 65**. In each policy build, run `lab-run`, wait for the shell prompt, and quit. In each `lab-trace.log`, extract from `cache-demo-begin` through `cache-demo-end` as in Lab 10. The automated `lab-cache` target checks the original sequence, so use the interactive trace for the changed workload.

## Investigate

1. Predict the hit or miss and victim for each of those three requests under each policy. Then compare your table with the recorded sequence.
2. Use the block-to-sector mapping from Lab 8 to calculate the difference in ATA reads. Keep the disk and filesystem choices from Lab 9 fixed.
3. Compare this result with Part A. Which request changed the result, and why can one fixture establish a behavioral difference without establishing that one policy wins on every workload?

**Submit** both tables, one eviction excerpt per policy, and the ATA sector-read totals across the demo interval, including the initial 32 fills. Restore the starter source after capturing the traces.

[Back to Lab 10](<../Lab 10.md>) · [Exercise index](README.md) · [Lab index](../README.md)
